// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief Nordic nrfx I2C slave API implementation fragment.
 */
/// @brief Initializes the slave for the TWIS.
template<typename Config>
static status initialize_slave() noexcept
{
#if MICROHAL_NORDIC_HAS_TWIS
    if constexpr (requires {
                      Config::binding::scl_pin;
                      Config::binding::sda_pin;
                  })
    {
        if (Config::instance_index >= std::size(detail::twis_instances) || Config::own_address == 0U ||
            Config::own_address > 0x7FU)
        {
            return status::invalid_argument;
        }
        if (Config::address_mode != i2c_address_mode::seven_bit)
        {
            return status::unsupported;
        }
        auto& instance = detail::twis_instances[Config::instance_index];
        if (nrfx_twis_init_check(&instance))
        {
            return status::busy;
        }
        nrfx_twis_config_t config{};
        config.scl_pin            = Config::binding::scl_pin;
        config.sda_pin            = Config::binding::sda_pin;
        config.addr[0]            = Config::own_address;
        config.scl_pull           = NRF_GPIO_PIN_PULLUP;
        config.sda_pull           = NRF_GPIO_PIN_PULLUP;
        config.interrupt_priority = 7U;
        return detail::serial_initialize(
            instance.p_reg, 5U, [driver = &instance, &config]
            { return nrfx_twis_init(driver, &config, detail::twis_callbacks[Config::instance_index]); });
    }
#endif
    return status::unsupported;
}

/// @brief Submits a transfer using the configured slave peripheral.
template<typename Config, auto Handler>
static status slave_transfer(std::span<const std::uint8_t> transmit_buffer,
                             std::span<std::uint8_t>       receive_buffer) noexcept
{
#if MICROHAL_NORDIC_HAS_TWIS
    if (Config::instance_index >= std::size(detail::twis_instances) ||
        (transmit_buffer.empty() == receive_buffer.empty()) || !detail::serial_count_valid(transmit_buffer.size()) ||
        !detail::serial_count_valid(receive_buffer.size()))
    {
        return status::invalid_argument;
    }
    auto& instance = detail::twis_instances[Config::instance_index];
    if (!nrfx_twis_init_check(&instance))
    {
        return status::unsupported;
    }
    auto& state = detail::twis_states[Config::instance_index];
    if (!state.transfer.begin(detail::notify<Handler>))
    {
        return status::busy;
    }
    state.tx               = transmit_buffer;
    state.rx               = receive_buffer;
    state.pending_complete = false;
    nrfx_twis_enable(&instance);
    return status::ok;
#else
    (void)transmit_buffer;
    (void)receive_buffer;
    return status::unsupported;
#endif
}

/// @brief Performs the configured master transfer.
template<typename Config, auto Handler>
static status master_transfer(std::span<const std::uint8_t> transmit_buffer, std::span<std::uint8_t> receive_buffer,
                              std::uint16_t address) noexcept
{
#if MICROHAL_NORDIC_HAS_TWIM
    if (Config::instance_index >= detail::twim_instance_count || (transmit_buffer.empty() && receive_buffer.empty()) ||
        !detail::serial_count_valid(transmit_buffer.size()) || !detail::serial_count_valid(receive_buffer.size()) ||
        address > 0x7FU)
    {
        return status::invalid_argument;
    }
    if (Config::address_mode != i2c_address_mode::seven_bit)
    {
        return status::unsupported;
    }
    auto* instance = detail::twim_instance(Config::instance_index);
    if (!nrfx_twim_init_check(instance))
    {
        return status::unsupported;
    }
    nrfx_twim_xfer_desc_t descriptor{};
    descriptor.address       = static_cast<std::uint8_t>(address);
    const auto transmit_type = receive_buffer.empty() ? NRFX_TWIM_XFER_TX : NRFX_TWIM_XFER_TXRX;
    descriptor.type          = transmit_buffer.empty() ? NRFX_TWIM_XFER_RX : transmit_type;
    descriptor.p_primary_buf =
        // The SDK uses a mutable pointer for read-only transmit
        // data.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
        transmit_buffer.empty() ? receive_buffer.data() : const_cast<std::uint8_t*>(transmit_buffer.data());
    descriptor.primary_length   = transmit_buffer.empty() ? receive_buffer.size() : transmit_buffer.size();
    descriptor.p_secondary_buf  = transmit_buffer.empty() ? nullptr : receive_buffer.data();
    descriptor.secondary_length = transmit_buffer.empty() ? 0U : receive_buffer.size();
    auto& state                 = detail::twim_states[Config::instance_index];
    if (!state.begin(detail::notify<Handler>))
    {
        return status::busy;
    }
    const auto result = detail::driver_result(nrfx_twim_xfer(instance, &descriptor, 0U));
    if (result != status::ok)
    {
        state.completion = nullptr;
        state.finish(result);
    }
    return result;
#else
    (void)transmit_buffer;
    (void)receive_buffer;
    (void)address;
    return status::unsupported;
#endif
}

/**
 * @brief Releases a bus held low by a target using the nrfx TWIM recovery sequence.
 * @details Applies to master configurations that supply SCL/SDA pins. nrfx drives the pins itself (it clocks SCL up
 *          to nine times until SDA is released, then generates a STOP), and it may do so only while the TWIM driver
 *          is uninitialized. An initialized instance is therefore uninitialized, recovered and re-initialized with
 *          this configuration (re-applying the polled-mode interrupt mask); if that re-initialization fails its status
 *          is returned, even when SDA also stayed low, and the instance must be initialized again. The TWIM claim on
 *          the shared register block is held while the pins are driven, so an uninitialized instance whose block is
 *          owned by another serial personality reports @ref status::busy without touching the pins. Returns
 *          @ref status::busy while a transfer is active and @ref status::io_error when
 *          SDA is still low after the sequence. Needs the nrfx `nrfx_twi_twim.c` source in the application, and
 *          nrfx releases that provide `nrfx_twim_bus_recover`; otherwise it reports @ref status::unsupported.
 */
template<typename Config>
static status recover_bus() noexcept
{
#if MICROHAL_NORDIC_HAS_TWIM
    if constexpr (serial_slave_enabled<Config>() || !detail::twim_pins_available<Config>() ||
                  !detail::twim_bus_recover_available<std::uint32_t>())
    {
        return status::unsupported;
    }
    else
    {
        if (Config::instance_index >= detail::twim_instance_count)
        {
            return status::invalid_argument;
        }
        auto* instance = detail::twim_instance(Config::instance_index);
        if (detail::twim_states[Config::instance_index].active.load())
        {
            return status::busy;
        }

        // Hold the TWIM claim while nrfx drives the pins so another personality sharing this register block cannot
        // own them; an initialized instance already holds it, an uninitialized one takes it for the sequence.
        const bool was_initialized = nrfx_twim_init_check(instance);
        if (was_initialized)
        {
            nrfx_twim_uninit(instance);
        }
        else if (const auto claimed = detail::serial_claim(instance->p_twim, 4U); claimed != status::ok)
        {
            return claimed;
        }
        const int recovered = nrfx_twim_bus_recover(detail::twim_scl_pin<Config>(), detail::twim_sda_pin<Config>());
        detail::serial_release(instance->p_twim, 4U);
        if (was_initialized)
        {
            const status restored = detail::initialize_twim<Config>();
            if (restored != status::ok)
            {
                return restored;
            }
#if MICROHAL_NORDIC_NRFX_PRESENT
            if constexpr (configured_transfer_mode<Config>() == transfer_mode::polled)
                NRFX_IRQ_DISABLE(nrfx_get_irq_number(instance->p_twim));
#endif
        }
        return (recovered != 0) ? status::io_error : status::ok;
    }
#else
    return status::unsupported;
#endif
}

/// @brief Attempts to cancel the active peripheral operation.
template<typename Config>
static status abort() noexcept
{
    // NOLINTNEXTLINE(bugprone-branch-clone) SDK feature guards remove the device-specific branch in this build.
    if constexpr (serial_slave_enabled<Config>())
    {
#if MICROHAL_NORDIC_HAS_TWIS
        if (Config::instance_index >= std::size(detail::twis_instances))
        {
            return status::invalid_argument;
        }
        auto& instance = detail::twis_instances[Config::instance_index];
        if (!nrfx_twis_init_check(&instance))
        {
            return status::unsupported;
        }
        auto& state = detail::twis_states[Config::instance_index].transfer;
        if (state.active.load())
        {
            nrfx_twis_disable(&instance);
            detail::twis_states[Config::instance_index].pending_complete = false;
            state.finish(status::error);
        }
        return status::ok;
#endif
    }
    else
    {
#if MICROHAL_NORDIC_HAS_TWIM
        if (Config::instance_index >= detail::twim_instance_count)
        {
            return status::invalid_argument;
        }
        auto* instance = detail::twim_instance(Config::instance_index);
        if (!nrfx_twim_init_check(instance))
        {
            return status::unsupported;
        }
        auto& state = detail::twim_states[Config::instance_index];
        if (state.active.load())
        {
            nrfx_twim_disable(instance);
            nrfx_twim_enable(instance);
            state.finish(status::error);
        }
        return status::ok;
#endif
    }
    return status::unsupported;
}

/// @brief Queries the current or most recently completed transfer status.
template<typename Config>
static status transfer_status() noexcept
{
    // NOLINTNEXTLINE(bugprone-branch-clone) SDK feature guards remove the device-specific branch in this build.
    if constexpr (serial_slave_enabled<Config>())
    {
#if MICROHAL_NORDIC_HAS_TWIS
        if (Config::instance_index >= std::size(detail::twis_instances))
        {
            return status::invalid_argument;
        }
        auto& state = detail::twis_states[Config::instance_index].transfer;
        if (!state.complete.load(std::memory_order_acquire) &&
            !nrfx_twis_init_check(&detail::twis_instances[Config::instance_index]))
        {
            return status::unsupported;
        }
        return state.current_status();
#endif
    }
    else
    {
#if MICROHAL_NORDIC_HAS_TWIM
        if (Config::instance_index >= detail::twim_instance_count)
        {
            return status::invalid_argument;
        }
        auto& state = detail::twim_states[Config::instance_index];
        if (!state.complete.load(std::memory_order_acquire) &&
            !nrfx_twim_init_check(detail::twim_instance(Config::instance_index)))
        {
            return status::unsupported;
        }
        return state.current_status();
#endif
    }
    return status::unsupported;
}

/// @brief Dispatches the pending backend event.
template<typename Config>
static status dispatch() noexcept
{
    // NOLINTNEXTLINE(bugprone-branch-clone) SDK feature guards remove the device-specific branch in this build.
    if constexpr (serial_slave_enabled<Config>())
    {
#if MICROHAL_NORDIC_HAS_TWIS
        if (Config::instance_index >= std::size(detail::twis_instances))
        {
            return status::invalid_argument;
        }
        auto& instance = detail::twis_instances[Config::instance_index];
        if (!nrfx_twis_init_check(&instance))
        {
            return status::unsupported;
        }
        nrfx_twis_irq_handler(&instance);
        // nrfx TWIS commits its state machine after invoking the driver callback.
        // Notify only after it returns, so a completion may safely arm another transfer.
        detail::twis_complete(Config::instance_index);
        return status::ok;
#endif
    }
    else
    {
#if MICROHAL_NORDIC_HAS_TWIM
        if (Config::instance_index >= detail::twim_instance_count)
        {
            return status::invalid_argument;
        }
        auto* instance = detail::twim_instance(Config::instance_index);
        if (!nrfx_twim_init_check(instance))
        {
            return status::unsupported;
        }
        nrfx_twim_irq_handler(instance);
        return status::ok;
#endif
    }
    return status::unsupported;
}
