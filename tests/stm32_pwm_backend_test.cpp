// SPDX-License-Identifier: Apache-2.0
// Exercises the STM32 LL and HAL PWM backends against a register-level TIM fake: compare values for 32-bit periods,
// full-duty saturation on 16-bit timers, BDTR.MOE on advanced timers, and a shared counter that keeps running while
// another channel still drives an output. The TIM register blocks are mapped at their STM32 addresses because the
// backends derive the instance pointer from `binding::base_address`.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/mman.h>

struct TIM_TypeDef
{
  volatile std::uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER, CNT, PSC, ARR, RCR, CCR1, CCR2, CCR3, CCR4,
      BDTR;
};

#define TIM2_BASE 0x40000000UL
#define TIM3_BASE 0x40000400UL
#define TIM1_BASE 0x40010000UL
#define TIM2 (reinterpret_cast<TIM_TypeDef*>(TIM2_BASE))
#define TIM3 (reinterpret_cast<TIM_TypeDef*>(TIM3_BASE))
#define TIM1 (reinterpret_cast<TIM_TypeDef*>(TIM1_BASE))

#define TIM_CR1_CEN (1UL << 0U)
#define TIM_BDTR_MOE (1UL << 15U)
#define TIM_CCER_CC1E (1UL << 0U)
#define TIM_CCER_CC1P (1UL << 1U)
#define TIM_CCER_CC1NE (1UL << 2U)
#define TIM_CCER_CC2E (1UL << 4U)
#define TIM_CCER_CC2NE (1UL << 6U)
#define TIM_CCER_CC3E (1UL << 8U)
#define TIM_CCER_CC3NE (1UL << 10U)
#define TIM_CCER_CC4E (1UL << 12U)
#define READ_REG(REG) ((REG))

// Only TIM2 has a 32-bit counter; only TIM1 is an advanced-control (break) timer.
#define IS_TIM_INSTANCE(INSTANCE) ((INSTANCE) == TIM1 || (INSTANCE) == TIM2 || (INSTANCE) == TIM3)
#define IS_TIM_32B_COUNTER_INSTANCE(INSTANCE) ((INSTANCE) == TIM2)
#define IS_TIM_BREAK_INSTANCE(INSTANCE) ((INSTANCE) == TIM1)

namespace fake
{
// Hardware model: 16-bit timers drop the upper half of ARR and CCRx writes.
inline std::uint32_t width_mask(const TIM_TypeDef* tim)
{
  return IS_TIM_32B_COUNTER_INSTANCE(tim) ? 0xFFFF'FFFFU : 0xFFFFU;
}
inline void write_ccr(TIM_TypeDef* tim, const unsigned channel_index, const std::uint32_t value)
{
  const std::uint32_t masked = value & width_mask(tim);
  if (channel_index == 0U)
    tim->CCR1 = masked;
  else if (channel_index == 1U)
    tim->CCR2 = masked;
  else if (channel_index == 2U)
    tim->CCR3 = masked;
  else
    tim->CCR4 = masked;
}
inline std::uint32_t read_ccr(const TIM_TypeDef* tim, const unsigned channel_index)
{
  if (channel_index == 0U)
    return tim->CCR1;
  if (channel_index == 1U)
    return tim->CCR2;
  if (channel_index == 2U)
    return tim->CCR3;
  return tim->CCR4;
}
inline constexpr std::uint32_t all_output_enables =
    TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E | TIM_CCER_CC1NE | TIM_CCER_CC2NE | TIM_CCER_CC3NE;
} // namespace fake

// ---- LL TIM (semantics of the real inline register accessors) ----
enum ErrorStatus
{
  SUCCESS = 0,
  ERROR = 1
};
struct LL_TIM_InitTypeDef
{
  std::uint16_t Prescaler;
  std::uint32_t CounterMode, Autoreload, ClockDivision, RepetitionCounter;
};
struct LL_TIM_OC_InitTypeDef
{
  std::uint32_t OCMode, OCState, OCNState, CompareValue, OCPolarity, OCNPolarity, OCIdleState, OCNIdleState;
};
#define LL_TIM_CHANNEL_CH1 TIM_CCER_CC1E
#define LL_TIM_CHANNEL_CH2 TIM_CCER_CC2E
#define LL_TIM_CHANNEL_CH3 TIM_CCER_CC3E
#define LL_TIM_CHANNEL_CH4 TIM_CCER_CC4E
#define LL_TIM_COUNTERMODE_UP 0x00U
#define LL_TIM_COUNTERMODE_DOWN 0x10U
#define LL_TIM_COUNTERMODE_CENTER_UP_DOWN 0x60U
#define LL_TIM_CLOCKDIVISION_DIV1 0x00U
#define LL_TIM_OCMODE_PWM1 0x60U
#define LL_TIM_OCSTATE_ENABLE TIM_CCER_CC1E
#define LL_TIM_OCPOLARITY_HIGH 0x00U
#define LL_TIM_OCPOLARITY_LOW TIM_CCER_CC1P

inline unsigned ll_channel_index(const std::uint32_t channel)
{
  return channel == LL_TIM_CHANNEL_CH1   ? 0U
         : channel == LL_TIM_CHANNEL_CH2 ? 1U
         : channel == LL_TIM_CHANNEL_CH3 ? 2U
                                         : 3U;
}
inline ErrorStatus LL_TIM_Init(TIM_TypeDef* tim, const LL_TIM_InitTypeDef* init)
{
  tim->PSC = init->Prescaler;
  tim->ARR = init->Autoreload & fake::width_mask(tim);
  return SUCCESS;
}
inline ErrorStatus LL_TIM_OC_Init(TIM_TypeDef* tim, const std::uint32_t channel, const LL_TIM_OC_InitTypeDef* init)
{
  const unsigned shift = 4U * ll_channel_index(channel);
  tim->CCER = tim->CCER & ~((TIM_CCER_CC1E | TIM_CCER_CC1P) << shift);
  tim->CCER = tim->CCER | ((init->OCState | init->OCPolarity) << shift);
  fake::write_ccr(tim, ll_channel_index(channel), init->CompareValue);
  return SUCCESS;
}
inline std::uint32_t LL_TIM_GetAutoReload(const TIM_TypeDef* tim)
{
  return tim->ARR;
}
inline void LL_TIM_SetAutoReload(TIM_TypeDef* tim, const std::uint32_t value)
{
  tim->ARR = value & fake::width_mask(tim);
}
inline std::uint32_t LL_TIM_GetCounter(const TIM_TypeDef* tim)
{
  return tim->CNT;
}
inline void LL_TIM_SetCounter(TIM_TypeDef* tim, const std::uint32_t value)
{
  tim->CNT = value;
}
inline void LL_TIM_OC_SetCompareCH1(TIM_TypeDef* tim, const std::uint32_t value)
{
  fake::write_ccr(tim, 0U, value);
}
inline void LL_TIM_OC_SetCompareCH2(TIM_TypeDef* tim, const std::uint32_t value)
{
  fake::write_ccr(tim, 1U, value);
}
inline void LL_TIM_OC_SetCompareCH3(TIM_TypeDef* tim, const std::uint32_t value)
{
  fake::write_ccr(tim, 2U, value);
}
inline void LL_TIM_OC_SetCompareCH4(TIM_TypeDef* tim, const std::uint32_t value)
{
  fake::write_ccr(tim, 3U, value);
}
inline std::uint32_t LL_TIM_IC_GetCaptureCH1(const TIM_TypeDef* tim)
{
  return tim->CCR1;
}
inline std::uint32_t LL_TIM_IC_GetCaptureCH2(const TIM_TypeDef* tim)
{
  return tim->CCR2;
}
inline std::uint32_t LL_TIM_IC_GetCaptureCH3(const TIM_TypeDef* tim)
{
  return tim->CCR3;
}
inline std::uint32_t LL_TIM_IC_GetCaptureCH4(const TIM_TypeDef* tim)
{
  return tim->CCR4;
}
inline void LL_TIM_CC_EnableChannel(TIM_TypeDef* tim, const std::uint32_t channels)
{
  tim->CCER = tim->CCER | channels;
}
inline void LL_TIM_CC_DisableChannel(TIM_TypeDef* tim, const std::uint32_t channels)
{
  tim->CCER = tim->CCER & ~channels;
}
inline void LL_TIM_EnableAllOutputs(TIM_TypeDef* tim)
{
  tim->BDTR = tim->BDTR | TIM_BDTR_MOE;
}
inline void LL_TIM_DisableAllOutputs(TIM_TypeDef* tim)
{
  tim->BDTR = tim->BDTR & ~TIM_BDTR_MOE;
}
inline void LL_TIM_EnableCounter(TIM_TypeDef* tim)
{
  tim->CR1 = tim->CR1 | TIM_CR1_CEN;
}
inline void LL_TIM_DisableCounter(TIM_TypeDef* tim)
{
  tim->CR1 = tim->CR1 & ~TIM_CR1_CEN;
}

// ---- HAL TIM (semantics of HAL_TIM_PWM_Start/Stop and the register macros) ----
enum HAL_StatusTypeDef
{
  HAL_OK,
  HAL_ERROR,
  HAL_BUSY,
  HAL_TIMEOUT
};
struct TIM_Base_InitTypeDef
{
  std::uint32_t Prescaler, CounterMode, Period, ClockDivision, RepetitionCounter, AutoReloadPreload;
};
struct TIM_HandleTypeDef
{
  TIM_TypeDef* Instance;
  TIM_Base_InitTypeDef Init;
};
struct TIM_OC_InitTypeDef
{
  std::uint32_t OCMode, Pulse, OCPolarity, OCNPolarity, OCFastMode, OCIdleState, OCNIdleState;
};
#define TIM_CHANNEL_1 0x0U
#define TIM_CHANNEL_2 0x4U
#define TIM_CHANNEL_3 0x8U
#define TIM_CHANNEL_4 0xCU
#define TIM_COUNTERMODE_UP 0x00U
#define TIM_COUNTERMODE_DOWN 0x10U
#define TIM_CLOCKDIVISION_DIV1 0x00U
#define TIM_AUTORELOAD_PRELOAD_DISABLE 0x00U
#define TIM_OCMODE_PWM1 0x60U
#define TIM_OCPOLARITY_HIGH 0x00U
#define TIM_OCPOLARITY_LOW TIM_CCER_CC1P
#define TIM_OCFAST_DISABLE 0x00U

inline HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef* htim)
{
  htim->Instance->PSC = htim->Init.Prescaler;
  htim->Instance->ARR = htim->Init.Period & fake::width_mask(htim->Instance);
  return HAL_OK;
}
inline HAL_StatusTypeDef HAL_TIM_Base_Start(TIM_HandleTypeDef* htim)
{
  htim->Instance->CR1 = htim->Instance->CR1 | TIM_CR1_CEN;
  return HAL_OK;
}
inline HAL_StatusTypeDef HAL_TIM_Base_Stop(TIM_HandleTypeDef* htim)
{
  htim->Instance->CR1 = htim->Instance->CR1 & ~TIM_CR1_CEN;
  return HAL_OK;
}
inline std::uint32_t HAL_TIM_ReadCapturedValue(const TIM_HandleTypeDef* htim, const std::uint32_t channel)
{
  return fake::read_ccr(htim->Instance, channel / 4U);
}
inline HAL_StatusTypeDef HAL_TIM_PWM_Init(TIM_HandleTypeDef* htim)
{
  return HAL_TIM_Base_Init(htim);
}
inline HAL_StatusTypeDef HAL_TIM_PWM_ConfigChannel(TIM_HandleTypeDef* htim, const TIM_OC_InitTypeDef* config,
                                                   const std::uint32_t channel)
{
  const unsigned shift = channel;
  htim->Instance->CCER = (htim->Instance->CCER & ~(TIM_CCER_CC1P << shift)) | (config->OCPolarity << shift);
  fake::write_ccr(htim->Instance, channel / 4U, config->Pulse);
  return HAL_OK;
}
inline HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef* htim, const std::uint32_t channel)
{
  htim->Instance->CCER = htim->Instance->CCER | (TIM_CCER_CC1E << channel);
  if (IS_TIM_BREAK_INSTANCE(htim->Instance))
    htim->Instance->BDTR = htim->Instance->BDTR | TIM_BDTR_MOE;
  htim->Instance->CR1 = htim->Instance->CR1 | TIM_CR1_CEN;
  return HAL_OK;
}
inline HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef* htim, const std::uint32_t channel)
{
  htim->Instance->CCER = htim->Instance->CCER & ~(TIM_CCER_CC1E << channel);
  if ((htim->Instance->CCER & fake::all_output_enables) == 0U)
  {
    if (IS_TIM_BREAK_INSTANCE(htim->Instance))
      htim->Instance->BDTR = htim->Instance->BDTR & ~TIM_BDTR_MOE;
    htim->Instance->CR1 = htim->Instance->CR1 & ~TIM_CR1_CEN;
  }
  return HAL_OK;
}
#define __HAL_TIM_SET_COMPARE(HANDLE, CHANNEL, COMPARE) fake::write_ccr((HANDLE)->Instance, (CHANNEL) / 4U, (COMPARE))
#define __HAL_TIM_SET_AUTORELOAD(HANDLE, AUTORELOAD)                                                                   \
  ((HANDLE)->Instance->ARR = (AUTORELOAD) & fake::width_mask((HANDLE)->Instance))
#define __HAL_TIM_GET_AUTORELOAD(HANDLE) ((HANDLE)->Instance->ARR)
#define __HAL_TIM_GET_COUNTER(HANDLE) ((HANDLE)->Instance->CNT)
#define __HAL_TIM_SET_COUNTER(HANDLE, COUNTER) ((HANDLE)->Instance->CNT = (COUNTER))

#include "microhal/backends/stm32/hal/traits.hpp"
#include "microhal/backends/stm32/ll/traits.hpp"
#include "microhal/pwm/pwm.hpp"

namespace
{
using microhal::pwm_polarity;
using microhal::status;

// TIM2: 32-bit counter. 84 MHz at 1 Hz needs an 84'000'000-tick period (the reviewer's overflow example).
struct tim2_binding final
{
  static constexpr std::uintptr_t base_address{TIM2_BASE};
  static constexpr std::uint32_t timer_clock_hz{84'000'000U};
  static constexpr std::uint32_t period_max{0xFFFF'FFFFU};
};
// TIM3: 16-bit counter with a 65'536-tick period, so a full-duty compare (65'536) does not fit in CCR.
struct tim3_binding final
{
  static constexpr std::uintptr_t base_address{TIM3_BASE};
  static constexpr std::uint32_t timer_clock_hz{65'536'000U};
  static constexpr std::uint32_t period_max{65'536U};
};
// TIM1: advanced-control timer whose outputs are gated by BDTR.MOE.
struct tim1_binding final
{
  static constexpr std::uintptr_t base_address{TIM1_BASE};
  static constexpr std::uint32_t timer_clock_hz{72'000'000U};
};

using tim2_ch1 = microhal::pwm::pwm_config<2U, 1U, 1U, pwm_polarity::active_high, false, tim2_binding>;
using tim3_ch1 = microhal::pwm::pwm_config<3U, 1U, 1'000U, pwm_polarity::active_high, false, tim3_binding>;
using tim1_ch1 = microhal::pwm::pwm_config<1U, 1U, 1'000U, pwm_polarity::active_high, false, tim1_binding>;
using tim1_ch2 = microhal::pwm::pwm_config<1U, 2U, 1'000U, pwm_polarity::active_high, false, tim1_binding>;
static_assert(tim2_ch1::period == 84'000'000U && tim3_ch1::period == 65'536U && tim1_ch1::period == 36'000U);

template <typename Backend, typename Config> using pwm = microhal::pwm::output<Backend, Config>;
using ll = microhal::stm32_ll_tag;
using hal = microhal::stm32_hal_tag;

constexpr std::uintptr_t register_window_base{TIM2_BASE};
constexpr std::size_t register_window_size{0x2'0000U};

int failures{};

void expect(const bool condition, const char* what)
{
  if (!condition)
  {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

bool map_registers()
{
  int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#if defined(MAP_FIXED_NOREPLACE)
  flags |= MAP_FIXED_NOREPLACE;
#endif
  // NOLINTNEXTLINE(performance-no-int-to-ptr): the fake must live at the fixed STM32 TIM addresses.
  void* const wanted = reinterpret_cast<void*>(register_window_base);
  void* const mapped = mmap(wanted, register_window_size, PROT_READ | PROT_WRITE, flags, -1, 0);
  return mapped == wanted;
}

void reset_registers()
{
  // NOLINTNEXTLINE(performance-no-int-to-ptr)
  std::memset(reinterpret_cast<void*>(register_window_base), 0, register_window_size);
}

template <typename Backend> void initialize_programs_timer(const char* backend)
{
  reset_registers();
  std::printf("[%s] initialize\n", backend);
  expect(pwm<Backend, tim2_ch1>::initialize() == status::ok, "TIM2 initialize succeeds");
  expect(TIM2->ARR == 83'999'999U, "ARR = period - 1 on a 32-bit timer");
  expect(TIM2->PSC == 0U, "prescaler programmed");
  expect(pwm<Backend, tim1_ch1>::initialize() == status::ok, "TIM1 initialize succeeds");
  expect(TIM1->ARR == 35'999U && TIM1->PSC == 1U, "TIM1 72 MHz / 1 kHz uses prescaler 2 and 36'000 ticks");
}

template <typename Backend> void wide_period_duty_does_not_overflow(const char* backend)
{
  reset_registers();
  std::printf("[%s] 32-bit duty\n", backend);
  expect(pwm<Backend, tim2_ch1>::initialize() == status::ok, "TIM2 initialize succeeds");
  expect(pwm<Backend, tim2_ch1>::set_duty_cycle(500U) == status::ok, "50% duty accepted");
  expect(TIM2->CCR1 == 42'000'000U, "50% of 84'000'000 ticks (32-bit multiply would give 3'345'294)");
  expect(pwm<Backend, tim2_ch1>::set_duty_cycle(1'000U) == status::ok, "100% duty accepted");
  expect(TIM2->CCR1 == 84'000'000U, "full duty equals the period");
  expect(pwm<Backend, tim2_ch1>::set_duty_cycle(0U) == status::ok, "0% duty accepted");
  expect(TIM2->CCR1 == 0U, "zero duty");
  expect(pwm<Backend, tim2_ch1>::set_duty_cycle(1'001U) == status::invalid_argument, "duty above 1000 rejected");
  expect(TIM2->CCR1 == 0U, "rejected duty leaves CCR untouched");
}

template <typename Backend> void sixteen_bit_full_duty_saturates(const char* backend)
{
  reset_registers();
  std::printf("[%s] 16-bit full duty\n", backend);
  expect(pwm<Backend, tim3_ch1>::initialize() == status::ok, "TIM3 initialize succeeds");
  expect(TIM3->ARR == 65'535U, "65'536-tick period fills the 16-bit ARR");
  expect(pwm<Backend, tim3_ch1>::set_duty_cycle(1'000U) == status::ok, "100% duty accepted");
  expect(TIM3->CCR1 == 65'535U, "full duty saturates instead of wrapping to 0");
  expect(pwm<Backend, tim3_ch1>::set_duty_cycle(500U) == status::ok, "50% duty accepted");
  expect(TIM3->CCR1 == 32'768U, "half of 65'536 ticks");
}

template <typename Backend> void advanced_timer_outputs_and_shared_counter(const char* backend)
{
  reset_registers();
  std::printf("[%s] start/stop\n", backend);
  expect(pwm<Backend, tim1_ch1>::initialize() == status::ok && pwm<Backend, tim1_ch2>::initialize() == status::ok,
         "TIM1 channels initialize");
  expect(pwm<Backend, tim1_ch1>::start() == status::ok && pwm<Backend, tim1_ch2>::start() == status::ok,
         "TIM1 channels start");
  expect((TIM1->CCER & (TIM_CCER_CC1E | TIM_CCER_CC2E)) == (TIM_CCER_CC1E | TIM_CCER_CC2E), "both outputs enabled");
  expect((TIM1->BDTR & TIM_BDTR_MOE) != 0U, "advanced timer main output enabled");
  expect((TIM1->CR1 & TIM_CR1_CEN) != 0U, "counter running");

  expect(pwm<Backend, tim1_ch1>::stop() == status::ok, "channel 1 stops");
  expect((TIM1->CCER & TIM_CCER_CC1E) == 0U, "channel 1 output disabled");
  expect((TIM1->CCER & TIM_CCER_CC2E) != 0U, "channel 2 output still enabled");
  expect((TIM1->CR1 & TIM_CR1_CEN) != 0U, "shared counter keeps running for channel 2");
  expect((TIM1->BDTR & TIM_BDTR_MOE) != 0U, "main output stays enabled for channel 2");

  expect(pwm<Backend, tim1_ch2>::stop() == status::ok, "channel 2 stops");
  expect((TIM1->CR1 & TIM_CR1_CEN) == 0U, "last channel stops the counter");
  expect((TIM1->BDTR & TIM_BDTR_MOE) == 0U, "last channel disables the main output");

  // A complementary output enabled by the application also keeps the timer running.
  expect(pwm<Backend, tim1_ch1>::start() == status::ok, "channel 1 restarts");
  TIM1->CCER = TIM1->CCER | TIM_CCER_CC1NE;
  expect(pwm<Backend, tim1_ch1>::stop() == status::ok, "channel 1 stops again");
  expect((TIM1->CR1 & TIM_CR1_CEN) != 0U, "complementary output keeps the counter running");

  reset_registers();
  expect(pwm<Backend, tim2_ch1>::initialize() == status::ok && pwm<Backend, tim2_ch1>::start() == status::ok,
         "TIM2 starts");
  expect(TIM2->BDTR == 0U, "general-purpose timer has no main output to enable");
  expect((TIM2->CR1 & TIM_CR1_CEN) != 0U, "TIM2 counter running");
}

template <typename Backend> void run(const char* backend)
{
  initialize_programs_timer<Backend>(backend);
  wide_period_duty_does_not_overflow<Backend>(backend);
  sixteen_bit_full_duty_saturates<Backend>(backend);
  advanced_timer_outputs_and_shared_counter<Backend>(backend);
}
} // namespace

int main()
{
  if (!map_registers())
  {
    std::puts("FAIL: cannot map the fake TIM registers at their STM32 addresses");
    return 1;
  }
  run<ll>("LL");
  run<hal>("HAL");
  if (failures == 0)
    std::puts("stm32_pwm_backend: all checks passed");
  return failures == 0 ? 0 : 1;
}
