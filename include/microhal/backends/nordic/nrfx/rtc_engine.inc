// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief Nordic nrfx real-time clock implementation fragment.
 */
// Included inside microhal::backends::nordic::nrfx.
namespace system_detail
{
struct rtc_clock
{
    std::uint64_t high_ticks{};
    std::uint64_t last_counter{};
    std::uint64_t origin_us{};
    std::uint64_t epoch_us{};
    std::uint64_t alarm_us{};
    std::uint64_t periodic_us{};
    std::uint32_t period_us{};
    std::uint32_t period_ticks{};
    std::uint64_t periodic_ticks{};
    void (*alarm)() noexcept {};
    void (*periodic)() noexcept {};
    bool initialized{};
    bool calendar_set{};
#if MICROHAL_NORDIC_HAS_GRTC
    std::array<nrfx_grtc_channel_t, 2> channels{};
#endif
};
inline std::array<rtc_clock,
#if MICROHAL_NORDIC_HAS_RTC
                  std::size(detail::rtc_instances)
#else
                  1U
#endif
                  >
    // The SDK callbacks share this peripheral state
    // with the foreground driver.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
    clocks{};
#if MICROHAL_NORDIC_HAS_RTC
/// @brief Returns the raw tick count from the configured clock.
inline std::uint64_t raw_ticks(std::uint8_t index) noexcept
{
    auto& state    = std::span{clocks}[index];
    auto& instance = std::span{detail::rtc_instances}[index];
    auto  high     = state.high_ticks;
    auto  ticks    = nrfx_rtc_counter_get(&instance);
    if (nrf_rtc_event_check(instance.p_reg, NRF_RTC_EVENT_OVERFLOW))
    {
        high += 1ULL << 24U;
        ticks = nrfx_rtc_counter_get(&instance);
    }
    return high + ticks;
}
#endif
/// @brief Returns the raw time value in microseconds.
inline std::uint64_t raw_us(std::uint8_t index) noexcept
{
#if MICROHAL_NORDIC_HAS_GRTC
    constexpr std::uint64_t mask    = (static_cast<std::uint64_t>(NRF_GRTC_SYSCOUNTER_CCH_MASK) << 32U) | UINT32_MAX;
    auto&                   state   = std::span{clocks}[index];
    const auto              counter = nrfx_grtc_syscounter_get() & mask;
    if (counter < state.last_counter)
    {
        state.high_ticks += mask + 1U;
    }
    state.last_counter = counter;
    return state.high_ticks + counter;
#elif MICROHAL_NORDIC_HAS_RTC
    const auto ticks = raw_ticks(index);
    return (ticks / 32768U) * 1000000ULL + ((ticks % 32768U) * 1000000ULL) / 32768U;
#else
    (void)index;
    return 0U;
#endif
}
enum class compare_slot : std::uint8_t
{
    alarm,
    periodic
};
/// @brief Schedules the backend operation.
inline status schedule(std::uint8_t index, compare_slot selected, std::uint64_t when) noexcept
{
    const auto slot = static_cast<std::uint8_t>(selected);
#if MICROHAL_NORDIC_HAS_GRTC
    constexpr std::uint64_t mask = (static_cast<std::uint64_t>(NRF_GRTC_SYSCOUNTER_CCH_MASK) << 32U) | UINT32_MAX;
    return detail::driver_result(
        nrfx_grtc_syscounter_cc_absolute_set(&std::span{std::span{clocks}[index].channels}[slot], when & mask, true));
#elif MICROHAL_NORDIC_HAS_RTC
    const auto ticks = microutil::us_to_ticks(when, 32768U);
    return detail::driver_result(nrfx_rtc_cc_set(&std::span{detail::rtc_instances}[index], slot,
                                                 static_cast<std::uint32_t>(ticks & 0xFFFFFFU), true));
#else
    (void)index;
    (void)slot;
    (void)when;
    return status::unsupported;
#endif
}
/// @brief Disables the selected backend resource.
inline void disable(std::uint8_t index, compare_slot selected) noexcept
{
    const auto slot = static_cast<std::uint8_t>(selected);
#if MICROHAL_NORDIC_HAS_GRTC
    (void)nrfx_grtc_syscounter_cc_disable(std::span{std::span{clocks}[index].channels}[slot].channel);
#elif MICROHAL_NORDIC_HAS_RTC
    (void)nrfx_rtc_cc_disable(&std::span{detail::rtc_instances}[index], slot);
#else
    (void)index;
    (void)slot;
#endif
}
/// @brief Handles a backend event for the active operation.
inline void event(std::uint8_t index, compare_slot selected) noexcept
{
    const auto slot  = static_cast<std::uint8_t>(selected);
    auto&      state = std::span{clocks}[index];
    const auto now   = raw_us(index);
    if (slot == 0U)
    {
        if (now < state.alarm_us)
        {
            (void)schedule(index, compare_slot::alarm, state.alarm_us);
            return;
        }
        disable(index, compare_slot::alarm);
        const auto callback = state.alarm;
        state.alarm         = nullptr;
        if (callback != nullptr)
        {
            callback();
        }
    }
    else if (state.periodic != nullptr)
    {
#if MICROHAL_NORDIC_HAS_RTC
        const auto ticks = raw_ticks(index);
        state.periodic_ticks += ((ticks - state.periodic_ticks) / state.period_ticks + 1U) * state.period_ticks;
        if (state.period_ticks > 1U)
        {
            (void)nrfx_rtc_cc_set(&std::span{detail::rtc_instances}[index], 1U,
                                  static_cast<std::uint32_t>(state.periodic_ticks & 0xFFFFFFU), true);
        }
#else
        state.periodic_us += ((now - state.periodic_us) / state.period_us + 1U) * state.period_us;
        (void)schedule(index, compare_slot::periodic, state.periodic_us);
#endif
        state.periodic();
    }
}
#if MICROHAL_NORDIC_HAS_RTC
/// @brief Handles an RTC event.
inline void rtc_event(nrf_rtc_event_t event_id, void* context) noexcept
{
    const auto index = static_cast<std::uint8_t>(static_cast<rtc_clock*>(context) - clocks.data());
    if (event_id == NRF_RTC_EVENT_OVERFLOW)
    {
        std::span{clocks}[index].high_ticks += 1ULL << 24U;
    }
    else if (event_id == NRF_RTC_EVENT_COMPARE_0)
    {
        event(index, compare_slot::alarm);
    }
    else if (event_id == NRF_RTC_EVENT_COMPARE_1 || event_id == NRF_RTC_EVENT_TICK)
    {
        event(index, compare_slot::periodic);
    }
}
#endif
}  // namespace system_detail

struct rtc_api final
{
    /// @brief Returns the index associated with the configured resource.
    template<typename Config>
    static constexpr std::uint8_t index() noexcept
    {
        if constexpr (requires { Config::instance_index; })
        {
            return Config::instance_index;
        }
        return 0U;
    }
    /// @copybrief microhal::rtc::controller::initialize
    template<typename Config>
    static status initialize() noexcept
    {
#if MICROHAL_NORDIC_HAS_RTC || MICROHAL_NORDIC_HAS_GRTC
        constexpr auto slot_index = index<Config>();
        if (slot_index >= std::size(system_detail::clocks))
        {
            return status::invalid_argument;
        }
        auto& state = system_detail::clocks[slot_index];
        if (state.initialized)
        {
            return status::busy;
        }
#if MICROHAL_NORDIC_HAS_GRTC
        if (!nrfx_grtc_init_check())
        {
            auto result = detail::driver_result(nrfx_grtc_init(7U));
            if (result != status::ok)
            {
                return result;
            }
#if NRFY_GRTC_HAS_EXTENDED
            std::uint8_t main_channel{};
            const auto   started = nrfx_grtc_syscounter_start(true, &main_channel);
            if (started != 0 && started != -EALREADY)
            {
                return detail::driver_result(started);
            }
#endif
        }
        nrfx_grtc_active_request_set(true);
        std::uint32_t remaining = 1000000U;
        while (!nrfx_grtc_ready_check() && remaining)
        {
            --remaining;
        }
        if (!remaining)
        {
            return status::timeout;
        }
        for (std::uint8_t slot = 0U; slot < 2U; ++slot)
        {
            auto&      channel = std::span{state.channels}[slot];
            const auto result  = detail::driver_result(nrfx_grtc_channel_alloc(&channel.channel));
            if (result != status::ok)
            {
                if (slot != 0U)
                {
                    (void)nrfx_grtc_channel_free(state.channels[0].channel);
                }
                return result;
            }
            channel.p_context = &state;
            channel.handler   = [](std::int32_t identifier, std::uint64_t, void* context)
            {
                auto& current = *static_cast<system_detail::rtc_clock*>(context);
                system_detail::event(0U, identifier == current.channels[0].channel
                                             ? system_detail::compare_slot::alarm
                                             : system_detail::compare_slot::periodic);
            };
        }
#else
        nrfx_rtc_config_t config{};
        config.prescaler          = 0U;
        config.interrupt_priority = 7U;
        config.p_context          = &state;
        const auto result         = detail::driver_result(
            nrfx_rtc_init(&std::span{detail::rtc_instances}[slot_index], &config, system_detail::rtc_event));
        if (result != status::ok)
        {
            return result;
        }
        nrfx_rtc_overflow_enable(&std::span{detail::rtc_instances}[slot_index], true);
        nrfx_rtc_enable(&std::span{detail::rtc_instances}[slot_index]);
#endif
        state.origin_us   = system_detail::raw_us(slot_index);
        state.initialized = true;
        return status::ok;
#else
        return status::unsupported;
#endif
    }
    /// @brief Sets the calendar for the RTC.
    template<typename Config, typename Date>
    static status set_calendar(const Date& date) noexcept
    {
        if (!calendar::valid(date))
        {
            return status::invalid_argument;
        }
        return set_epoch<Config>(calendar::seconds(date) * 1000000ULL, true);
    }
    /// @brief Sets the time for the RTC.
    template<typename Config>
    static status set_time(std::uint8_t hour, std::uint8_t minute, std::uint8_t second) noexcept
    {
        if (hour >= 24U || minute >= 60U || second >= 60U)
        {
            return status::invalid_argument;
        }
        return set_epoch<Config>((hour * 3600ULL + minute * 60ULL + second) * 1000000ULL, false);
    }
    /// @brief Returns the calendar for the RTC.
    template<typename Config, typename Date>
    static status get_calendar(Date& date) noexcept
    {
        const auto value = now<Config>();
        if (!value)
        {
            return value.error();
        }
        calendar::split(value.value() / 1000000ULL, date);
        if (!system_detail::clocks[index<Config>()].calendar_set)
        {
            date.year = date.month = date.day = 0U;
        }
        return status::ok;
    }
    /// @brief Returns the time for the RTC.
    template<typename Config>
    // Parameter order and scalar types follow the existing API
    // contract.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static status get_time(std::uint8_t& hour, std::uint8_t& minute, std::uint8_t& second) noexcept
    {
        const auto value = now<Config>();
        if (!value)
        {
            return value.error();
        }
        const auto seconds = value.value() / 1000000ULL;
        hour               = static_cast<std::uint8_t>((seconds / 3600U) % 24U);
        minute             = static_cast<std::uint8_t>((seconds / 60U) % 60U);
        second             = static_cast<std::uint8_t>(seconds % 60U);
        return status::ok;
    }
    /// @brief Returns the RTC subsecond position in microseconds.
    template<typename Config>
    static result<std::uint32_t> get_subsecond_us() noexcept
    {
        const auto value = now<Config>();
        if (!value)
        {
            return value.error();
        }
        return static_cast<std::uint32_t>(value.value() % 1000000ULL);
    }
    /// @copybrief microhal::rtc::controller::enable_alarm
    template<typename Config, auto Handler, typename Date>
    static status enable_alarm(const Date& date) noexcept
    {
        const auto current = now<Config>();
        if (!current)
        {
            return current.error();
        }
        std::uint64_t target{};
        if (date.year || date.month || date.day)
        {
            if (!calendar::valid(date) || !system_detail::clocks[index<Config>()].calendar_set)
            {
                return status::invalid_argument;
            }
            target = calendar::seconds(date) * 1000000ULL;
            if (target <= current.value())
            {
                return status::invalid_argument;
            }
        }
        else
        {
            if (date.hour >= 24U || date.minute >= 60U || date.second >= 60U)
            {
                return status::invalid_argument;
            }
            target = (current.value() / 86400000000ULL) * 86400000000ULL +
                     (date.hour * 3600ULL + date.minute * 60ULL + date.second) * 1000000ULL;
            if (target <= current.value())
            {
                target += 86400000000ULL;
            }
        }
#if MICROHAL_NORDIC_HAS_RTC || MICROHAL_NORDIC_HAS_GRTC
        const auto saved = __get_PRIMASK();
        __disable_irq();
        auto& state    = system_detail::clocks[index<Config>()];
        state.alarm_us = state.origin_us + target - state.epoch_us;
        state.alarm    = []() noexcept { detail::notify<Handler>(status::ok); };
        const auto result =
            system_detail::schedule(index<Config>(), system_detail::compare_slot::alarm, state.alarm_us);
        if (result != status::ok)
        {
            state.alarm = nullptr;
        }
        __set_PRIMASK(saved);
        return result;
#else
        return status::unsupported;
#endif
    }
    /// @brief Enables a periodic RTC event.
    template<typename Config, auto Handler>
    static status enable_periodic(std::uint32_t period_us) noexcept
    {
        const auto current = now<Config>();
        if (!current)
        {
            return current.error();
        }
        if (period_us == 0U)
        {
            return status::invalid_argument;
        }
#if MICROHAL_NORDIC_HAS_RTC
        if ((static_cast<std::uint64_t>(period_us) * 32768U) % 1000000U != 0U)
        {
            return status::invalid_argument;
        }
#endif
#if MICROHAL_NORDIC_HAS_RTC || MICROHAL_NORDIC_HAS_GRTC
        const auto saved = __get_PRIMASK();
        __disable_irq();
        auto& state     = system_detail::clocks[index<Config>()];
        state.period_us = period_us;
#if MICROHAL_NORDIC_HAS_RTC
        nrfx_rtc_tick_disable(&std::span{detail::rtc_instances}[index<Config>()]);
        state.period_ticks = static_cast<std::uint32_t>((static_cast<std::uint64_t>(period_us) * 32768U) / 1000000U);
        if (state.period_ticks >= (1U << 24U))
        {
            __set_PRIMASK(saved);
            return status::invalid_argument;
        }
        state.periodic_ticks = system_detail::raw_ticks(index<Config>()) + state.period_ticks;
#endif
        state.periodic_us = system_detail::raw_us(index<Config>()) + period_us;
        state.periodic    = []() noexcept { detail::notify<Handler>(status::ok); };
        const auto result =
            system_detail::schedule(index<Config>(), system_detail::compare_slot::periodic, state.periodic_us);
        if (result != status::ok)
        {
            state.periodic = nullptr;
        }
        __set_PRIMASK(saved);
        return result;
#else
        return status::unsupported;
#endif
    }
    /// @brief Disables the RTC's periodic event.
    template<typename Config>
    static status disable_periodic() noexcept
    {
        const auto current = now<Config>();
        if (!current)
        {
            return current.error();
        }
        system_detail::disable(index<Config>(), system_detail::compare_slot::periodic);
#if MICROHAL_NORDIC_HAS_RTC
        nrfx_rtc_tick_disable(&std::span{detail::rtc_instances}[index<Config>()]);
#endif
        system_detail::clocks[index<Config>()].periodic = nullptr;
        return status::ok;
    }
    /// @brief Sets the date and time for the RTC.
    template<typename Config>
    static status set_date_time(const microhal::rtc::date_time& date) noexcept
    {
        if (date.year == 0U && date.month == 0U && date.day == 0U)
        {
            return set_time<Config>(date.hour, date.minute, date.second);
        }
        return set_calendar<Config>(date);
    }
    /// @brief Returns the date and time for the RTC.
    template<typename Config>
    static result<microhal::rtc::date_time> get_date_time() noexcept
    {
        microhal::rtc::date_time date{};
        const auto               result = get_calendar<Config>(date);
        if (result != status::ok)
        {
            return result;
        }
        return date;
    }
    /// @copybrief microhal::rtc::controller::read_subsecond_us
    template<typename Config>
    static result<std::uint32_t> read_subsecond_us() noexcept
    {
        return get_subsecond_us<Config>();
    }
    /// @brief Enables the periodic interrupt for the RTC.
    template<typename Config, auto Handler>
    static status enable_periodic_irq(std::uint32_t frequency_hz) noexcept
    {
#if MICROHAL_NORDIC_HAS_RTC
        const auto current = now<Config>();
        if (!current)
        {
            return current.error();
        }
        if (frequency_hz == 0U || frequency_hz > 32768U || 32768U % frequency_hz != 0U)
        {
            return status::invalid_argument;
        }
        const auto saved = __get_PRIMASK();
        __disable_irq();
        auto& state = system_detail::clocks[index<Config>()];
        system_detail::disable(index<Config>(), system_detail::compare_slot::periodic);
        nrfx_rtc_tick_disable(&std::span{detail::rtc_instances}[index<Config>()]);
        state.period_ticks   = 32768U / frequency_hz;
        state.periodic_ticks = system_detail::raw_ticks(index<Config>()) + state.period_ticks;
        state.periodic       = []() noexcept { detail::notify<Handler>(status::ok); };
        status result        = status::ok;
        if (state.period_ticks == 1U)
        {
            nrfx_rtc_tick_enable(&std::span{detail::rtc_instances}[index<Config>()], true);
        }
        else
        {
            result = detail::driver_result(nrfx_rtc_cc_set(&std::span{detail::rtc_instances}[index<Config>()], 1U,
                                                           static_cast<std::uint32_t>(state.periodic_ticks & 0xFFFFFFU),
                                                           true));
        }
        if (result != status::ok)
        {
            state.periodic = nullptr;
        }
        __set_PRIMASK(saved);
        return result;
#else
        if (frequency_hz == 0U || frequency_hz > 1000000U || 1000000U % frequency_hz != 0U)
        {
            return status::invalid_argument;
        }
        return enable_periodic<Config, Handler>(1000000U / frequency_hz);
#endif
    }
    /// @copybrief microhal::rtc::controller::disable_periodic_irq
    template<typename Config>
    static status disable_periodic_irq() noexcept
    {
        return disable_periodic<Config>();
    }
    /// @brief Handles the interrupt for the RTC.
    static void handle_interrupt(std::uint8_t slot_index = 0U) noexcept
    {
#if MICROHAL_NORDIC_HAS_GRTC
        if (slot_index == 0U)
        {
            nrfx_grtc_irq_handler();
        }
#elif MICROHAL_NORDIC_HAS_RTC
        if (slot_index < std::size(detail::rtc_instances))
        {
            nrfx_rtc_irq_handler(&std::span{detail::rtc_instances}[slot_index]);
        }
#else
        (void)slot_index;
#endif
    }

private:
    /// @brief Returns the current time from the configured source.
    template<typename Config>
    static result<std::uint64_t> now() noexcept
    {
        constexpr auto slot_index = index<Config>();
        if (slot_index >= std::size(system_detail::clocks))
        {
            return status::invalid_argument;
        }
        const auto& state = system_detail::clocks[slot_index];
        if (!state.initialized)
        {
            return status::unsupported;
        }
#if MICROHAL_NORDIC_HAS_RTC || MICROHAL_NORDIC_HAS_GRTC
        const auto saved = __get_PRIMASK();
        __disable_irq();
        const auto value = state.epoch_us + system_detail::raw_us(slot_index) - state.origin_us;
        __set_PRIMASK(saved);
        return value;
#else
        return status::unsupported;
#endif
    }
    /// @brief Sets the epoch for the RTC.
    template<typename Config>
    static status set_epoch(std::uint64_t epoch, bool calendar_set) noexcept
    {
        const auto current = now<Config>();
        if (!current)
        {
            return current.error();
        }
#if MICROHAL_NORDIC_HAS_RTC || MICROHAL_NORDIC_HAS_GRTC
        const auto saved = __get_PRIMASK();
        __disable_irq();
        auto& state = system_detail::clocks[index<Config>()];
        system_detail::disable(index<Config>(), system_detail::compare_slot::alarm);
        state.alarm        = nullptr;
        state.origin_us    = system_detail::raw_us(index<Config>());
        state.epoch_us     = epoch;
        state.calendar_set = calendar_set;
        __set_PRIMASK(saved);
        return status::ok;
#else
        (void)epoch;
        (void)calendar_set;
        return status::unsupported;
#endif
    }
};
