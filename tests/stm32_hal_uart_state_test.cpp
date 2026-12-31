// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercises the production direction/streaming engine without emulating a UART register block.
#include "microhal/backends/stm32/hal/traits.hpp"

#include <array>
#include <cassert>

enum HAL_StatusTypeDef : std::uint8_t
{
    HAL_OK,
    HAL_ERROR,
    HAL_BUSY,
    HAL_TIMEOUT
};
// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static std::uint32_t ticks{};
std::uint32_t        HAL_GetTick()
{
    return ticks++;
}
#include "microhal/backends/stm32/hal/serial_modes.hpp"

namespace
{
using microhal::status;
using microhal::transfer_mode;
struct handle
{
    void (*tx)(handle*){};
    void (*rx)(handle*){};
    void (*error)(handle*){};
    void (*event)(handle*, std::uint16_t){};
};
struct driver
{
    using handle_type                   = ::handle;
    static constexpr bool     callbacks = true, idle_supported = true;
    static inline handle_type device_handle{};
    static inline bool        tx_ready = true, rx_ready = true, circular_value{};
    static inline bool        tx_failure{}, rx_failure{true};
    static inline int         event_kind{};
    static inline status      stop_result = status::ok, start_result = status::ok;
    static inline void (*on_start)(){};
    static inline int tx_stops{}, rx_stops{}, irq_calls{}, dma_calls{};
    template<typename Config>
    static auto& handle()
    {
        return device_handle;
    }
    template<typename Config>
    static status initialize()
    {
        return status::ok;
    }
    static bool direction_ready(handle_type& /*unused*/, bool is_transmit) { return is_transmit ? tx_ready : rx_ready; }
    static bool circular(handle_type& /*unused*/) { return circular_value; }
    static status error(handle_type& /*unused*/) { return status::io_error; }
    static bool   transmit_error(handle_type& /*unused*/) { return tx_failure; }
    static bool   receive_error(handle_type& /*unused*/) { return rx_failure; }
    static bool   half_event(handle_type& /*unused*/) { return event_kind == 1; }
    static bool   full_event(handle_type& /*unused*/) { return event_kind == 2; }
    static auto&  tx_callback(handle_type& /*unused*/) { return device_handle.tx; }
    static auto&  rx_callback(handle_type& /*unused*/) { return device_handle.rx; }
    static auto&  error_callback(handle_type& /*unused*/) { return device_handle.error; }
    static auto&  event_callback(handle_type& /*unused*/) { return device_handle.event; }
    static void   interrupt(handle_type& /*unused*/) { ++irq_calls; }
    static void   dma_interrupt(handle_type& /*unused*/) { ++dma_calls; }
    static status stop_direction(handle_type& /*unused*/, bool is_transmit)
    {
        ++(is_transmit ? tx_stops : rx_stops);
        if (device_handle.error != nullptr)
        {
            device_handle.error(&device_handle);
        }
        return stop_result;
    }
    template<typename Config>
    static status start(handle_type& /*unused*/, std::span<const std::uint8_t> /*unused*/,
                        std::span<std::uint8_t> /*unused*/, std::uint16_t /*unused*/, bool /*unused*/, bool /*unused*/)
    {
        if (on_start)
        {
            on_start();
        }
        return start_result;
    }
    template<typename Config>
    static status start_idle(handle_type& /*unused*/, std::span<std::uint8_t> /*unused*/)
    {
        return start_result;
    }
};
using engine = microhal::backends::stm32::hal::uart_engine<driver>;
template<transfer_mode Mode>
struct config
{
    static constexpr auto transfer_mode_value = Mode;
    static constexpr auto timeout_ms          = 3U;
};
using polled = config<transfer_mode::polled>;
using irq    = config<transfer_mode::interrupt>;
using dma    = config<transfer_mode::dma>;
static_assert(sizeof(engine::state<polled>()) < sizeof(engine::state<irq>()));
static_assert(sizeof(engine::state<irq>()) < sizeof(engine::state<dma>()));
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
int                           tx_done{}, rx_done{}, events{}, previous_calls{};
status                        tx_result{}, rx_result{}, event_result{};
std::array<std::uint8_t*, 16> starts{};
std::array<std::size_t, 16>   lengths{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
void tx_handler(status result)
{
    ++tx_done;
    tx_result = result;
}
void rx_handler(status result)
{
    ++rx_done;
    rx_result = result;
}
void stream_handler(status result, std::span<std::uint8_t> bytes)
{
    assert(events < static_cast<int>(lengths.size()));
    const auto index  = static_cast<std::size_t>(events++);
    starts.at(index)  = bytes.data();
    lengths.at(index) = bytes.size();
    event_result      = result;
}
void previous(handle* /*unused*/)
{
    ++previous_calls;
}
void previous_event(handle* /*unused*/, std::uint16_t /*unused*/)
{
    ++previous_calls;
}
void restore_originals()
{
    driver::device_handle = {previous, previous, previous, previous_event};
}
}  // namespace

// Standard assert expands each check into a conditional in this stateful test.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
int main()
{
    std::array<std::uint8_t, 8> bytes{};
    restore_originals();
    assert((engine::write<polled, nullptr>(bytes) == status::unsupported));
    assert(engine::initialize<polled>() == status::ok);
    assert((engine::write<polled, tx_handler>(bytes) == status::unsupported));
    assert((engine::start_receive_to_idle<polled, stream_handler>(bytes) == status::unsupported));
    driver::on_start = []
    {
        driver::on_start = nullptr;
        std::array<std::uint8_t, 1> nested{};
        assert((engine::write<polled, nullptr>(nested) == status::busy));
        assert(engine::initialize<polled>() == status::busy);
    };
    driver::start_result = status::timeout;
    assert((engine::write<polled, nullptr>(bytes) == status::timeout));
    assert(engine::transfer_status<polled>() == status::timeout && driver::on_start == nullptr);
    driver::start_result = status::ok;
    driver::rx_ready     = false;
    assert((engine::read<polled, nullptr>(bytes) == status::busy));
    driver::rx_ready = true;
    assert((engine::read<polled, nullptr>(bytes) == status::ok));
    assert(engine::tx_status<polled>() == status::timeout && engine::rx_status<polled>() == status::ok);
    assert(engine::transfer_status<polled>() == status::ok && engine::abort<polled>() == status::ok);
    assert(driver::device_handle.tx == previous && driver::device_handle.rx == previous &&
           driver::device_handle.error == previous);

    assert(engine::initialize<irq>() == status::ok);
    assert((engine::write<irq, tx_handler>(bytes) == status::ok));
    assert((engine::read<irq, rx_handler>(bytes) == status::ok));
    assert((engine::write<irq, tx_handler>(bytes) == status::busy));
    assert((engine::read<irq, rx_handler>(bytes) == status::busy));
    assert(engine::tx_status<irq>() == status::busy && engine::rx_status<irq>() == status::busy);
    assert(engine::initialize<irq>() == status::busy);
    assert(engine::abort_tx<irq>() == status::ok);
    assert(tx_done == 1 && tx_result == status::error && rx_done == 0);
    assert(driver::device_handle.tx == previous && driver::device_handle.error != previous);
    driver::device_handle.rx(&driver::device_handle);
    assert(rx_done == 1 && rx_result == status::ok);
    assert(driver::device_handle.rx == previous && driver::device_handle.error == previous);
    assert(previous_calls == 0);

    assert((engine::read<irq, rx_handler>(bytes) == status::ok));
    driver::stop_result = status::io_error;
    assert(engine::abort_rx<irq>() == status::io_error);
    assert((engine::read<irq, rx_handler>(bytes) == status::busy));
    assert(driver::device_handle.rx != previous && rx_done == 1);
    driver::device_handle.rx(&driver::device_handle);
    assert(rx_done == 1);  // Failed stop retains buffer ownership even if a stale completion fires.
    driver::stop_result = status::ok;
    assert(engine::abort_rx<irq>() == status::ok);
    assert(rx_done == 2 && driver::device_handle.rx == previous);
    assert((engine::write<irq, tx_handler>(bytes) == status::ok));
    assert((engine::read<irq, rx_handler>(bytes) == status::ok));
    driver::device_handle.error(&driver::device_handle);
    assert(rx_done == 3 && rx_result == status::io_error && tx_done == 1);
    driver::device_handle.tx(&driver::device_handle);
    assert(tx_done == 2 && tx_result == status::ok && driver::device_handle.error == previous);

    assert((engine::start_receive_to_idle<irq, stream_handler>(bytes) == status::ok));
    assert((engine::write<irq, tx_handler>(bytes) == status::ok));
    driver::device_handle.tx(&driver::device_handle);
    assert(tx_done == 3 && events == 0 && driver::device_handle.event != previous_event);
    driver::device_handle.event(&driver::device_handle, 3U);
    assert(events == 1 && lengths[0] == 3 && starts[0] == bytes.data());
    assert(driver::device_handle.event == previous_event && driver::device_handle.rx == previous);
    assert((engine::start_receive_to_idle<irq, stream_handler>({}) == status::invalid_argument));
    assert((engine::start_circular_rx<irq, stream_handler>(bytes) == status::unsupported));

    assert(engine::initialize<dma>() == status::ok);
    assert((engine::start_circular_rx<dma, stream_handler>(bytes) == status::unsupported));
    driver::circular_value = true;
    assert((engine::read<dma, rx_handler>(bytes) == status::unsupported));
    assert((engine::start_receive_to_idle<dma, stream_handler>(bytes) == status::unsupported));
    assert((engine::start_circular_rx<dma, stream_handler>(bytes) == status::ok));
    assert((engine::start_circular_rx<dma, stream_handler>(bytes) == status::busy));
    events = 0;
    driver::device_handle.event(&driver::device_handle, 2U);  // IDLE before half.
    driver::device_handle.event(&driver::device_handle, 4U);  // Half.
    driver::device_handle.event(&driver::device_handle, 4U);  // Duplicate IDLE.
    driver::device_handle.event(&driver::device_handle, 8U);  // Full.
    driver::device_handle.event(&driver::device_handle, 8U);  // Duplicate IDLE at full.
    driver::device_handle.event(&driver::device_handle, 0U);  // Alternate representation of the same wrap.
    driver::device_handle.event(&driver::device_handle, 3U);  // Wrapped IDLE.
    assert(events == 4);
    assert(lengths[0] == 2 && lengths[1] == 2 && lengths[2] == 4 && lengths[3] == 3);
    assert(starts[1] == bytes.data() + 2 && starts[2] == bytes.data() + 4 && starts[3] == bytes.data());
    assert(engine::rx_status<dma>() == status::busy);
    assert(driver::device_handle.event != previous_event);
    driver::device_handle.event(&driver::device_handle, 9U);  // Invalid vendor position cannot create an invalid span.
    assert(events == 4);
    assert(engine::handle_interrupt<dma>() == status::ok);
    assert(engine::handle_dma_interrupt<dma>() == status::ok);
    assert(driver::irq_calls == 1 && driver::dma_calls == 1);
    assert(engine::abort_rx<dma>() == status::ok);
    assert(events == 5 && lengths[4] == 0 && event_result == status::error);
    assert(driver::device_handle.event == previous_event && driver::device_handle.error == previous);

    driver::circular_value = false;
    assert((engine::start_receive_to_idle<dma, stream_handler>(bytes) == status::ok));
    driver::rx_ready = false;
    driver::device_handle.event(&driver::device_handle, 4U);  // HT is not finite completion.
    assert(events == 5 && engine::rx_status<dma>() == status::busy);
    driver::rx_ready = true;
    driver::device_handle.event(&driver::device_handle, 6U);
    assert(events == 6 && lengths[5] == 6 && engine::rx_status<dma>() == status::ok);

    driver::start_result = status::busy;
    assert((engine::start_receive_to_idle<dma, stream_handler>(bytes) == status::busy));
    assert(events == 6 && driver::device_handle.event == previous_event);
    driver::start_result = status::io_error;
    driver::stop_result  = status::io_error;
    assert((engine::start_receive_to_idle<dma, stream_handler>(bytes) == status::io_error));
    assert(events == 6 && driver::device_handle.event != previous_event);
    driver::stop_result = status::ok;
    assert(engine::abort_rx<dma>() == status::ok);
    assert(events == 6 && driver::device_handle.event == previous_event);
    driver::start_result = status::ok;
    assert((engine::write<irq, nullptr>(bytes) == status::timeout));
    assert(engine::tx_status<irq>() == status::timeout);
    const auto previous_tx_done = tx_done;
    const auto previous_rx_done = rx_done;
    assert((engine::read<irq, rx_handler>(bytes) == status::ok));
    driver::stop_result = status::io_error;
    assert(engine::abort_rx<irq>() == status::io_error);
    assert((engine::write<irq, tx_handler>(bytes) == status::ok));
    driver::stop_result = status::ok;
    driver::tx_failure  = true;
    driver::rx_failure  = false;
    driver::device_handle.error(&driver::device_handle);
    assert(tx_done == previous_tx_done + 1 && tx_result == status::io_error && rx_done == previous_rx_done);
    assert((engine::read<irq, rx_handler>(bytes) == status::busy));
    assert(engine::abort_rx<irq>() == status::ok);
    assert(rx_done == previous_rx_done + 1);
    events                 = 0;
    driver::circular_value = true;
    assert((engine::start_circular_rx<dma, stream_handler>(bytes) == status::ok));
    driver::device_handle.event(&driver::device_handle, 6U);
    driver::event_kind = 1;
    driver::device_handle.event(&driver::device_handle, 4U);  // Pending HT predates the IDLE range already delivered.
    assert(events == 1 && lengths[0] == 6);
    driver::event_kind = 2;
    driver::device_handle.event(&driver::device_handle, 8U);
    driver::event_kind = 0;
    driver::device_handle.event(&driver::device_handle, 2U);
    driver::device_handle.event(&driver::device_handle, 6U);
    driver::device_handle.event(&driver::device_handle, 2U);  // Wrapped IDLE beats the pending full DMA interrupt.
    assert(events == 6 && lengths[4] == 2 && lengths[5] == 2);
    driver::event_kind = 1;
    driver::device_handle.event(&driver::device_handle, 4U);  // An old-cycle half interrupt may also still be pending.
    assert(events == 6);
    driver::event_kind = 2;
    driver::device_handle.event(&driver::device_handle, 8U);
    assert(events == 6);
    driver::event_kind = 1;
    driver::device_handle.event(&driver::device_handle, 4U);
    assert(events == 7 && lengths[6] == 2);
    assert(engine::abort_rx<dma>() == status::ok);
}
