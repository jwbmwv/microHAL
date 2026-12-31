// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

#include "microhal/backends/stm32/adc_engine.hpp"
#include <array>
#include <cassert>

namespace
{
using namespace microhal;
struct config
{
    static constexpr unsigned instance_index = 1;
};
struct other_config
{
    static constexpr unsigned instance_index = 1;
};
struct triggered_config
{
    static constexpr unsigned instance_index = 1;
    static constexpr auto     trigger_edge   = adc_trigger_edge::rising;
};
struct hardware
{
    inline static bool                         eoc{}, overrun{}, running{}, dma{}, continuous{};
    inline static unsigned                     flags{}, stops{}, configurations{};
    inline static status                       next_start{status::ok}, next_config{status::ok}, next_stop{status::ok};
    inline static std::span<std::uint16_t>     destination{};
    inline static std::array<std::uint8_t, 16> sequence{};
    template<typename C>
    static status initialize()
    {
        return status::ok;
    }
    template<typename C>
    static status configure(std::span<const std::uint8_t> channels, bool settings, bool dma_channel, bool /*unused*/)
    {
        ++configurations;
        continuous = settings;
        dma        = dma_channel;
        eoc = overrun = false;
        for (unsigned i = 0; i < channels.size(); ++i)
        {
            sequence.at(i) = channels[i];
        }
        return next_config;
    }
    template<typename C>
    static status start()
    {
        running = next_start == status::ok;
        return next_start;
    }
    template<typename C>
    static status stop(bool /*unused*/)
    {
        if (next_stop == status::ok)
        {
            running = false;
        }
        ++stops;
        return next_stop;
    }
    template<typename C>
    static status wait()
    {
        return status::timeout;
    }
    template<typename C>
    static bool ready()
    {
        return eoc;
    }
    template<typename C>
    static bool error()
    {
        return overrun;
    }
    template<typename C>
    static std::uint16_t sample()
    {
        eoc = false;
        return 1234;
    }
    template<typename C>
    static status setup_dma(std::span<std::uint16_t> buffer, bool /*unused*/, bool /*unused*/)
    {
        destination = buffer;
        return status::ok;
    }
    template<typename C>
    static unsigned dma_flags()
    {
        auto pending_flags = flags;
        flags              = 0;
        return pending_flags;
    }
};
using api = backends::stm32::adc_detail::engine<hardware>;
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
unsigned                 calls{}, samples{}, blocks{};
status                   last{};
std::span<std::uint16_t> last_block{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
void sample_done(status transfer, std::uint16_t value) noexcept
{
    ++calls;
    last    = transfer;
    samples = value;
}
void other_done(status /*unused*/) noexcept
{
    assert(false);
}
void scan_done(status transfer) noexcept
{
    ++calls;
    last = transfer;
}
void stream_done(status transfer, std::span<std::uint16_t> block) noexcept
{
    ++blocks;
    last       = transfer;
    last_block = block;
}
void legacy_done() noexcept
{
    ++calls;
}
void sample_only_done(std::uint16_t value) noexcept
{
    ++calls;
    samples = value;
}
void finite_done(status transfer, std::span<std::uint16_t> block) noexcept
{
    assert(!hardware::running);
    stream_done(transfer, block);
}
void restart_done(status transfer, std::span<std::uint16_t> /*unused*/) noexcept
{
    ++blocks;
    assert(transfer == status::ok);
    assert(api::stop<config>() == status::ok);
    assert((api::start_async<config, sample_done>(3) == status::ok));
}
}  // namespace
// Standard assert expands each check into a conditional in this stateful test.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
int main()
{
    const std::array<std::uint8_t, 2> channels{3, 5};
    std::array<std::uint16_t, 8>      buffer{};
    assert(api::initialize<config>() == status::ok);
    assert((api::start_async<config, sample_done>(3) == status::ok));
    assert((api::start_async<other_config, other_done>(5) == status::busy));
    assert(api::read_blocking<other_config>(5).error() == status::busy);
    assert(api::initialize<other_config>() == status::busy);
    api::handle_interrupt<config>();
    assert(calls == 0);
    hardware::eoc = true;
    api::handle_interrupt<other_config>();
    assert(calls == 1 && samples == 1234 && last == status::ok && !hardware::running);
    api::handle_interrupt<config>();
    assert(calls == 1);
    assert(api::transfer_status<config>().value() == dma_transfer_state::complete);
    assert((api::start_async<config, sample_done>(3) == status::ok));
    hardware::overrun = true;
    api::handle_interrupt<config>();
    assert(calls == 2 && last == status::io_error);
    assert((api::start_dma_scan<config, scan_done>(channels, {}) == status::invalid_argument));
    assert((api::start_dma_stream<config, stream_done>(channels, std::span{buffer}.first<6>()) ==
            status::invalid_argument));
    assert((api::start_dma_scan<config, scan_done>(channels, buffer) == status::ok));
    assert(hardware::continuous);
    assert(hardware::destination.data() == buffer.data() && hardware::sequence[0] == 3 && hardware::sequence[1] == 5);
    hardware::flags = 1;
    api::handle_dma_interrupt<config>();
    assert(calls == 2);
    hardware::flags   = 2;
    hardware::overrun = true;
    api::handle_dma_interrupt<config>();
    assert(calls == 3 && last == status::ok);
    assert((api::start_dma_stream<config, stream_done>(channels, buffer) == status::ok));
    assert(hardware::continuous);
    hardware::flags = 1;
    api::handle_dma_interrupt<config>();
    assert(blocks == 1 && last_block.data() == buffer.data() && last_block.size() == 4);
    hardware::flags = 2;
    api::handle_dma_interrupt<config>();
    assert(blocks == 2 && last_block.data() == std::span{buffer}.subspan(4).data() && hardware::running);
    hardware::flags = 3;
    api::handle_dma_interrupt<config>();
    assert(blocks == 3 && last == status::io_error && last_block.empty() && !hardware::running);
    api::handle_dma_interrupt<config>();
    assert(blocks == 3);
    assert((api::start_dma_stream<config, stream_done>(channels, buffer) == status::ok));
    hardware::flags = 4;
    api::handle_dma_interrupt<config>();
    assert(blocks == 4 && last == status::io_error && last_block.empty() && !hardware::running);
    assert(api::transfer_status<config>().value() == dma_transfer_state::error);
    assert((api::start_async<config, sample_done>(3) == status::ok));
    assert(api::abort<config>() == status::ok && calls == 4 && last == status::error);
    assert(api::abort<config>() == status::ok && calls == 4);
    hardware::next_start = status::error;
    assert((api::start_async<config, sample_done>(3) == status::error));
    hardware::next_start = status::ok;
    assert(api::read_blocking<config>(3).error() == status::timeout);
    assert(api::start_continuous<config>(channels) == status::ok && hardware::continuous);
    assert(api::stop<config>() == status::ok && !hardware::running);
    assert((api::start_dma_stream<triggered_config, stream_done>(channels, buffer) == status::ok));
    assert(!hardware::continuous);
    assert(api::stop<triggered_config>() == status::ok);
    assert((api::start_async<config, legacy_done>(3) == status::ok));
    hardware::eoc = true;
    api::handle_interrupt<config>();
    assert(calls == 5);
    assert((api::start_dma_stream<config, restart_done>(channels, buffer, false) == status::ok));
    hardware::flags = 3;
    api::handle_dma_interrupt<config>();
    assert(blocks == 5);
    assert(api::transfer_status<config>().value() == dma_transfer_state::active);
    hardware::next_stop = status::timeout;
    assert(api::stop<config>() == status::timeout);
    assert((api::start_async<other_config, other_done>(5) == status::busy));
    hardware::next_stop = status::ok;
    assert(api::stop<config>() == status::ok);
    assert((api::start_async<config, sample_done>(3) == status::ok));
    assert(api::stop<config>() == status::ok);
    assert((api::start_dma_stream<config, stream_done>(channels, buffer, false) == status::ok));
    hardware::flags = 1;
    api::handle_dma_interrupt<config>();
    assert(blocks == 6 && last_block.data() == buffer.data() && hardware::running);
    hardware::flags = 2;
    api::handle_dma_interrupt<config>();
    assert(blocks == 7 && last_block.data() == std::span{buffer}.subspan(4).data() && !hardware::running);
    assert(api::transfer_status<config>().value() == dma_transfer_state::complete);
    assert((api::start_dma_stream<config, finite_done>(channels, buffer, false) == status::ok));
    hardware::flags = 3;
    api::handle_dma_interrupt<config>();
    assert(blocks == 9 && last == status::ok && last_block.data() == std::span{buffer}.subspan(4).data());
    assert(api::transfer_status<config>().value() == dma_transfer_state::complete);
    assert((api::start_async<config, sample_only_done>(3) == status::ok));
    hardware::eoc = true;
    api::handle_interrupt<config>();
    assert(calls == 6 && samples == 1234);
    assert((api::start_async<config, scan_done>(3) == status::ok));
    hardware::eoc = true;
    api::handle_interrupt<config>();
    assert(calls == 7 && last == status::ok);
}
