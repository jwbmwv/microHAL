// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief Nordic nrfx QSPI state and validation helpers.
 */
// Included inside the nrfx backend's detail namespace.
/// @brief Checks whether a QSPI address and transfer length fit the selected address width.
constexpr bool qspi_range_valid(const std::uint32_t address, const std::size_t size, const std::uint8_t address_bytes,
                                const std::size_t max_count) noexcept
{
    if ((address_bytes != 3U && address_bytes != 4U) || size == 0U || size > max_count)
    {
        return false;
    }
    const std::uint64_t limit = std::uint64_t{1U} << (address_bytes * 8U);
    return address < limit && size <= limit - address;
}
#if MICROHAL_NORDIC_HAS_QSPI
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The SDK callbacks share this peripheral state with
// the foreground driver.
inline nrfx_qspi_config_t qspi_configuration{};
inline std::atomic<bool>  qspi_active{false};
inline bool               qspi_mapped{false};
inline const void*        qspi_owner{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
/// @brief Provides an identity token for the QSPI configuration.
template<typename Config>
inline constexpr std::uint8_t qspi_owner_token{};
struct qspi_operation
{
    qspi_operation(qspi_operation&&)            = delete;
    qspi_operation& operator=(qspi_operation&&) = delete;

    const bool acquired{!qspi_active.exchange(true)};
    /// @brief Releases resources owned by this guard when it is destroyed.
    ~qspi_operation()
    {
        if (acquired)
        {
            qspi_active.store(false);
        }
    }
    /// @brief Creates a guard that attempts to claim the QSPI operation.
    qspi_operation() = default;
    /// @brief Disallows copying the operation guard.
    qspi_operation(const qspi_operation&) = delete;
    /// @brief Disallows copying the operation guard.
    qspi_operation& operator=(const qspi_operation&) = delete;
};
/// @brief Checks whether the configuration owns the initialized QSPI peripheral.
template<typename Config>
bool qspi_owned() noexcept
{
    return nrfx_qspi_init_check() && qspi_owner == &qspi_owner_token<Config>;
}
/// @brief Checks whether the board binding owns the QSPI memory-mapped window.
template<typename Config>
constexpr bool qspi_window_owned() noexcept
{
    // The binding owns the aperture; transitions run internally with mapped bus masters quiesced.
    if constexpr (requires { Config::binding::owns_xip_window; })
    {
        return Config::binding::owns_xip_window;
    }
    return false;
}
/// @brief Synchronizes memory and cache state after a QSPI mapping change.
inline void qspi_sync_mapping() noexcept
{
    __DSB();
#if MICROHAL_NORDIC_QSPI_HAS_CACHE
    if (nrf_cache_enable_check(NRF_CACHE))
    {
        nrf_cache_invalidate(NRF_CACHE);
    }
#endif
    __DSB();
    __ISB();
}
/// @brief Checks whether a command matches the configured memory-mapped QSPI operation.
inline bool qspi_memory_command(const qspi_command& command, const bool write) noexcept
{
    const auto& config        = qspi_configuration;
    const auto  address_bytes = config.prot_if.addrmode == NRF_QSPI_ADDRMODE_24BIT ? 3U : 4U;
    if (command.instruction_mode != qspi_io_mode::single || command.address_size_bytes != address_bytes ||
        (address_bytes == 3U && command.address > 0xFFFFFFU))
    {
        return false;
    }
    if (write)
    {
        if (command.dummy_cycles != 0U)
        {
            return false;
        }
        switch (config.prot_if.writeoc)
        {
        case NRF_QSPI_WRITEOC_PP:
            return command.instruction == 0x02U && command.address_mode == qspi_io_mode::single &&
                   command.data_mode == qspi_io_mode::single;
        case NRF_QSPI_WRITEOC_PP2O:
            return command.instruction == 0xA2U && command.address_mode == qspi_io_mode::single &&
                   command.data_mode == qspi_io_mode::dual;
        case NRF_QSPI_WRITEOC_PP4O:
            return command.instruction == 0x32U && command.address_mode == qspi_io_mode::single &&
                   command.data_mode == qspi_io_mode::quad;
        case NRF_QSPI_WRITEOC_PP4IO:
            return command.instruction == 0x38U && command.address_mode == qspi_io_mode::quad &&
                   command.data_mode == qspi_io_mode::quad;
        default:
            return false;
        }
    }
    switch (config.prot_if.readoc)
    {
    case NRF_QSPI_READOC_FASTREAD:
        return command.instruction == 0x0BU && command.address_mode == qspi_io_mode::single &&
               command.data_mode == qspi_io_mode::single && command.dummy_cycles == 8U;
    case NRF_QSPI_READOC_READ2O:
        return command.instruction == 0x3BU && command.address_mode == qspi_io_mode::single &&
               command.data_mode == qspi_io_mode::dual && command.dummy_cycles == 8U;
    case NRF_QSPI_READOC_READ4O:
        return command.instruction == 0x6BU && command.address_mode == qspi_io_mode::single &&
               command.data_mode == qspi_io_mode::quad && command.dummy_cycles == 8U;
    case NRF_QSPI_READOC_READ2IO:
        return command.instruction == 0xBBU && command.address_mode == qspi_io_mode::dual &&
               command.data_mode == qspi_io_mode::dual && command.dummy_cycles == 4U;
    case NRF_QSPI_READOC_READ4IO:
        return command.instruction == 0xEBU && command.address_mode == qspi_io_mode::quad &&
               command.data_mode == qspi_io_mode::quad && command.dummy_cycles == 6U;
    default:
        return false;
    }
}
#endif
