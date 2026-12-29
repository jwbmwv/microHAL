// SPDX-License-Identifier: Apache-2.0
// USBD driver model verifying receive staging and endpoint ownership.
#include "microhal/core/traits.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <cstring>
#include <span>

// NOLINTBEGIN(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define MICROHAL_NORDIC_HAS_USBD 1
#define MICROHAL_NORDIC_HAS_CLOCK 0
// NOLINTEND(cppcoreguidelines-macro-usage)
using nrfx_usbd_ep_t = std::uint8_t;
enum nrfx_usbd_ep_status_t : std::uint8_t
{
  NRFX_USBD_EP_OK,
  NRFX_USBD_EP_BUSY,
  NRFX_USBD_EP_WAITING,
  NRFX_USBD_EP_ABORTED
};
enum : std::uint8_t
{
  NRFX_USBD_EVT_RESET,
  NRFX_USBD_EVT_EPTRANSFER,
  NRFX_USBD_EVT_SETUP
};
struct nrfx_usbd_setup_t
{
};
struct nrfx_usbd_evt_t
{
  int type{};
  struct
  {
    struct
    {
      nrfx_usbd_ep_t ep{};
      nrfx_usbd_ep_status_t status{};
    } eptransfer;
  } data;
};
struct transfer
{
  void const* buffer{};
  std::size_t bytes{};
};
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define NRFX_USBD_EPIN(ep) static_cast<nrfx_usbd_ep_t>((ep) | 0x80U)
#define NRFX_USBD_EPOUT(ep) static_cast<nrfx_usbd_ep_t>(ep)
// NOLINTEND(cppcoreguidelines-macro-usage)
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Generate the SDK-specific names through token pasting.
#define NRFX_USBD_TRANSFER_IN(name, ptr, len, flags)                                                                   \
  struct transfer name                                                                                                 \
  {                                                                                                                    \
    ptr, len                                                                                                           \
  }
#define NRFX_USBD_TRANSFER_OUT(name, ptr, len)                                                                         \
  struct transfer name                                                                                                 \
  {                                                                                                                    \
    ptr, len                                                                                                           \
  }
// NOLINTEND(cppcoreguidelines-macro-usage)
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
static bool initialized{}, started{}, enabled{}, fail_submission{}, stuck_abort{};
static std::array<bool, 256> endpoints{}, stalled{};
static std::array<nrfx_usbd_ep_status_t, 256> statuses{};
static void (*callback)(nrfx_usbd_evt_t const*){};
static transfer submitted{};
static std::size_t received{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
// The fake must provide the CMSIS intrinsic
// name.
// NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
static std::uint32_t __get_PRIMASK()
{
  return 0U;
}
// NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) The fake must provide the CMSIS intrinsic name.
static void __disable_irq() {}
static void __set_PRIMASK(std::uint32_t /*unused*/) {}
// NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
static bool nrfx_usbd_init_check()
{
  return initialized;
}
static int nrfx_usbd_init(void (*handler)(nrfx_usbd_evt_t const*))
{
  callback = handler;
  initialized = true;
  return 0;
}
static bool nrfx_usbd_is_started()
{
  return started;
}
static bool nrfx_usbd_is_enabled()
{
  return enabled;
}
static void nrfx_usbd_enable()
{
  enabled = true;
}
static void nrfx_usbd_disable()
{
  enabled = false;
}
static void nrfx_usbd_start(bool /*unused*/)
{
  started = true;
}
static void nrfx_usbd_stop()
{
  started = false;
}
static void nrfx_usbd_setup_get(nrfx_usbd_setup_t* /*unused*/) {}
static bool nrfx_usbd_ep_enable_check(nrfx_usbd_ep_t endpoint_number)
{
  return endpoints.at(endpoint_number);
}
static void nrfx_usbd_ep_enable(nrfx_usbd_ep_t endpoint_number)
{
  endpoints.at(endpoint_number) = true;
}
static void nrfx_usbd_ep_max_packet_size_set(nrfx_usbd_ep_t /*unused*/, unsigned /*unused*/) {}
static int nrfx_usbd_ep_transfer(nrfx_usbd_ep_t endpoint_number, transfer const* next)
{
  if (fail_submission)
  {
    return -1;
  }
  submitted = *next;
  statuses.at(endpoint_number) = NRFX_USBD_EP_BUSY;
  return 0;
}
static nrfx_usbd_ep_status_t nrfx_usbd_ep_status_get(nrfx_usbd_ep_t endpoint_number, std::size_t* bytes)
{
  *bytes = received;
  return statuses.at(endpoint_number);
}
static void nrfx_usbd_ep_abort(nrfx_usbd_ep_t endpoint_number)
{
  statuses.at(endpoint_number) = stuck_abort ? NRFX_USBD_EP_WAITING : NRFX_USBD_EP_ABORTED;
}
static void nrfx_usbd_ep_stall(nrfx_usbd_ep_t endpoint_number)
{
  stalled.at(endpoint_number) = true;
}
static void nrfx_usbd_ep_stall_clear(nrfx_usbd_ep_t endpoint_number)
{
  stalled.at(endpoint_number) = false;
}
static bool nrfx_usbd_ep_stall_check(nrfx_usbd_ep_t endpoint_number)
{
  return stalled.at(endpoint_number);
}
static void nrfx_usbd_irq_handler() {}
namespace microhal::backends::nordic::nrfx
{
namespace detail
{
static status driver_result(int value)
{
  return value == 0 ? status::ok : status::busy;
}
} // namespace detail
#include "microhal/backends/nordic/nrfx/usb_engine.inc"
} // namespace microhal::backends::nordic::nrfx
struct config
{
  static constexpr bool device_mode = true, host_mode = false, otg_mode = false;
  static constexpr auto speed = microhal::usb_speed::full;
  struct binding
  {
    static void handle_setup(nrfx_usbd_setup_t const& /*unused*/) {}
    static microhal::status request_usb_clock()
    {
      return microhal::status::ok;
    }
  };
};
// Standard assert expands each check into a conditional in this stateful test.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
int main()
{
  using namespace microhal;
  using namespace microhal::backends::nordic::nrfx;
  assert(usb_api::initialize<config>() == status::ok);
  assert(usb_api::connect<config>() == status::ok);
  std::array<std::uint8_t, 8> buffer{};
  fail_submission = true;
  assert(usb_api::endpoint_receive<config>(1U, buffer) == 0U);
  assert(!system_detail::usb_rx[1].pending.load());
  fail_submission = false;
  assert(usb_api::endpoint_receive<config>(1U, buffer) == 0U);
  assert(submitted.buffer == system_detail::usb_rx[1].storage.data());
  assert(submitted.buffer != buffer.data() && buffer[0] == 0U);
  assert(usb_api::endpoint_status<config>(1U) == status::busy);
  constexpr std::array<std::uint8_t, 6> packet{1U, 2U, 3U, 4U, 5U, 6U};
  // Simulate the controller writing to the submitted receive
  // buffer.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  std::memcpy(const_cast<void*>(submitted.buffer), packet.data(), packet.size());
  received = packet.size();
  statuses[1] = NRFX_USBD_EP_OK;
  nrfx_usbd_evt_t complete{NRFX_USBD_EVT_EPTRANSFER, {{1U, NRFX_USBD_EP_OK}}};
  callback(&complete);
  assert(usb_api::endpoint_receive<config>(1U, std::span(buffer).first(4)) == 0U);
  assert(system_detail::usb_rx[1].complete.load() && buffer[0] == 0U);
  assert(usb_api::endpoint_receive<config>(1U, buffer) == packet.size());
  assert(std::memcmp(buffer.data(), packet.data(), packet.size()) == 0);
  assert(usb_api::endpoint_receive<config>(1U, buffer) == 0U);
  stuck_abort = true;
  assert(usb_api::endpoint_abort<config>(1U) == status::busy);
  assert(system_detail::usb_rx[1].pending.load());
  stuck_abort = false;
  assert(usb_api::endpoint_abort<config>(1U) == status::ok);
  assert(!system_detail::usb_rx[1].pending.load());
  assert(usb_api::endpoint_transmit<config>(0x81U, buffer) == status::ok);
  assert(submitted.buffer == buffer.data());
  assert(usb_api::endpoint_stall<config>(0x81U, true) == status::ok && stalled[0x81]);
  assert(usb_api::endpoint_stall<config>(0x81U, false) == status::ok && !stalled[0x81]);
  assert(usb_api::endpoint_receive<config>(1U, buffer) == 0U);
  nrfx_usbd_evt_t reset{NRFX_USBD_EVT_RESET, {}};
  callback(&reset);
  assert(!system_detail::usb_rx[1].pending.load() && !system_detail::usb_rx[1].complete.load());
  assert(usb_api::disconnect<config>() == status::ok && !started && !enabled);
}
