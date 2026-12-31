// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

// Exercises the STM32 LL and HAL PWM and timer capture/compare backends against a register-level TIM fake: compare
// values for 32-bit periods, full-duty saturation on 16-bit timers, BDTR.MOE on advanced timers, a shared counter that
// keeps running while another channel still drives an output, and interrupt-driven input capture and one-shot compare.
// The TIM register blocks are mapped at their STM32 addresses because the backends derive the instance pointer from
// `binding::base_address`.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <sys/mman.h>
#include <type_traits>

struct TIM_TypeDef;
namespace fake
{
void on_ccr_read(const volatile void* ccr, unsigned channel_index);
}

// TIMx_SR flags are rc_w0: writing 0 clears a flag and writing 1 leaves it unchanged.
struct rc_w0_register
{
    volatile std::uint32_t value;
    rc_w0_register&        operator=(const std::uint32_t written)
    {
        value = value & written;
        return *this;
    }
    operator std::uint32_t() const { return value; }
};

struct ccer_register
{
    volatile std::uint32_t value;
    ccer_register&         operator=(std::uint32_t written);
    operator std::uint32_t() const { return value; }
};

// Reading TIMx_CCRx clears CCxIF when the channel is configured as an input.
template<unsigned ChannelIndex>
struct ccr_register
{
    volatile std::uint32_t value;
    ccr_register&          operator=(const std::uint32_t written)
    {
        value = written;
        return *this;
    }
    operator std::uint32_t() const
    {
        fake::on_ccr_read(this, ChannelIndex);
        return value;
    }
};

struct TIM_TypeDef
{
    volatile std::uint32_t CR1, CR2, SMCR, DIER;
    rc_w0_register         SR;
    volatile std::uint32_t EGR, CCMR1, CCMR2;
    ccer_register          CCER;
    volatile std::uint32_t CNT, PSC, ARR, RCR;
    ccr_register<0U>       CCR1;
    ccr_register<1U>       CCR2;
    ccr_register<2U>       CCR3;
    ccr_register<3U>       CCR4;
    volatile std::uint32_t BDTR;
};
static_assert(std::is_standard_layout_v<TIM_TypeDef> && sizeof(TIM_TypeDef) == 18U * sizeof(std::uint32_t));

inline constexpr auto TIM2_BASE = 0x40000000UL;
inline constexpr auto TIM3_BASE = 0x40000400UL;
inline constexpr auto TIM1_BASE = 0x40010000UL;
// The fake maps its timers into the same fixed address window as the MCU.
inline TIM_TypeDef* timer_at(std::uintptr_t address) noexcept
{
    // The register interface
    // encodes pointers as numeric addresses.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
    return reinterpret_cast<TIM_TypeDef*>(address);
}
#define TIM2 timer_at(TIM2_BASE)
#define TIM3 timer_at(TIM3_BASE)
#define TIM1 timer_at(TIM1_BASE)

#define TIM_CR1_CEN (1UL << 0U)
#define TIM_BDTR_MOE (1UL << 15U)
#define TIM_CCER_CC1E (1UL << 0U)
#define TIM_CCER_CC1P (1UL << 1U)
#define TIM_CCER_CC1NE (1UL << 2U)
#define TIM_CCER_CC1NP (1UL << 3U)
#define TIM_CCER_CC2E (1UL << 4U)
#define TIM_CCER_CC2NE (1UL << 6U)
#define TIM_CCER_CC3E (1UL << 8U)
#define TIM_CCER_CC3NE (1UL << 10U)
#define TIM_CCER_CC4E (1UL << 12U)
#define TIM_DIER_CC1IE (1UL << 1U)
#define TIM_SR_CC1IF (1UL << 1U)
#define TIM_SR_CC1OF (1UL << 9U)
#define TIM_CCMR1_CC1S (3UL << 0U)
#define TIM_CCMR1_OC1M_3 (1UL << 16U)
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define READ_REG(REG) ((REG))

// Only TIM2 has a 32-bit counter; only TIM1 is an advanced-control (break) timer.
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define IS_TIM_INSTANCE(INSTANCE) ((INSTANCE) == TIM1 || (INSTANCE) == TIM2 || (INSTANCE) == TIM3)
#define IS_TIM_32B_COUNTER_INSTANCE(INSTANCE) ((INSTANCE) == TIM2)
#define IS_TIM_BREAK_INSTANCE(INSTANCE) ((INSTANCE) == TIM1)
#define IS_TIM_CC1_INSTANCE(INSTANCE) IS_TIM_INSTANCE(INSTANCE)
#define IS_TIM_CC2_INSTANCE(INSTANCE) IS_TIM_INSTANCE(INSTANCE)
// NOLINTEND(cppcoreguidelines-macro-usage)
// TIM3 is modelled as a two-channel timer so that the capture/compare channel-presence check is exercised.
// NOLINTBEGIN(cppcoreguidelines-macro-usage) Match the SDK macro interface used by the driver.
#define IS_TIM_CC3_INSTANCE(INSTANCE) ((INSTANCE) == TIM1 || (INSTANCE) == TIM2)
#define IS_TIM_CC4_INSTANCE(INSTANCE) ((INSTANCE) == TIM1 || (INSTANCE) == TIM2)
// NOLINTEND(cppcoreguidelines-macro-usage)

namespace fake
{
// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
inline bool edge_on_enable{};

// Hardware model: 16-bit timers drop the upper half of ARR and CCRx writes.
inline std::uint32_t width_mask(const TIM_TypeDef* tim)
{
    return IS_TIM_32B_COUNTER_INSTANCE(tim) ? 0xFFFF'FFFFU : 0xFFFFU;
}
inline void write_ccr(const unsigned channel_index, TIM_TypeDef* tim, const std::uint32_t value)
{
    const std::uint32_t masked = value & width_mask(tim);
    if (channel_index == 0U)
    {
        tim->CCR1 = masked;
    }
    else if (channel_index == 1U)
    {
        tim->CCR2 = masked;
    }
    else if (channel_index == 2U)
    {
        tim->CCR3 = masked;
    }
    else
    {
        tim->CCR4 = masked;
    }
}
inline std::uint32_t read_ccr(const TIM_TypeDef* tim, const unsigned channel_index)
{
    if (channel_index == 0U)
    {
        return tim->CCR1;
    }
    if (channel_index == 1U)
    {
        return tim->CCR2;
    }
    if (channel_index == 2U)
    {
        return tim->CCR3;
    }
    return tim->CCR4;
}
inline constexpr std::uint32_t all_output_enables =
    TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E | TIM_CCER_CC1NE | TIM_CCER_CC2NE | TIM_CCER_CC3NE;

void on_ccr_read(const volatile void* ccr, const unsigned channel_index)
{
    const auto address =
        // The register interface encodes pointers as numeric
        // addresses.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        reinterpret_cast<std::uintptr_t>(ccr) - offsetof(TIM_TypeDef, CCR1) - (channel_index * sizeof(std::uint32_t));
    // recovers the fake register block that owns this CCRx.
    // NOLINTNEXTLINE(performance-no-int-to-ptr,cppcoreguidelines-pro-type-reinterpret-cast)
    auto* const         tim       = reinterpret_cast<TIM_TypeDef*>(address);
    const std::uint32_t ccmr      = (channel_index < 2U) ? tim->CCMR1 : tim->CCMR2;
    const std::uint32_t selection = (ccmr >> ((channel_index % 2U) * 8U)) & TIM_CCMR1_CC1S;
    if (selection != 0U)
    {
        tim->SR.value = tim->SR.value & ~(TIM_SR_CC1IF << channel_index);
    }
}

// Hardware model of a capture event: latches @p ticks and raises CCxIF, or CCxOF when CCxIF is still pending.
inline void capture(TIM_TypeDef* tim, const unsigned channel, const std::uint32_t ticks)
{
    const std::uint32_t flag = TIM_SR_CC1IF << (channel - 1U);
    if ((tim->SR & flag) != 0U)
    {
        tim->SR.value = tim->SR.value | (TIM_SR_CC1OF << (channel - 1U));
    }
    tim->SR.value = tim->SR.value | flag;
    write_ccr(channel - 1U, tim, ticks);
}

// Hardware model of the counter reaching @p ticks: a compare match raises CCxIF when CCRx equals the counter.
inline void advance_to(TIM_TypeDef* tim, const std::uint32_t ticks)
{
    tim->CNT = ticks;
    for (unsigned index = 0U; index < 4U; ++index)
    {
        const std::uint32_t ccmr   = (index < 2U) ? tim->CCMR1 : tim->CCMR2;
        const bool          output = ((ccmr >> ((index % 2U) * 8U)) & TIM_CCMR1_CC1S) == 0U;
        if (output && (read_ccr(tim, index) == ticks))
        {
            tim->SR.value = tim->SR.value | (TIM_SR_CC1IF << index);
        }
    }
}
}  // namespace fake

ccer_register& ccer_register::operator=(const std::uint32_t written)
{
    value = written;
    if (fake::edge_on_enable && this == &TIM2->CCER && (written & TIM_CCER_CC1E) != 0U)
    {
        fake::edge_on_enable = false;
        fake::capture(TIM2, 1U, 1'234U);
    }
    return *this;
}

// ---- LL TIM (semantics of the real inline register accessors) ----
enum ErrorStatus : std::uint8_t
{
    SUCCESS = 0,
    ERROR   = 1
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
inline constexpr auto LL_TIM_COUNTERMODE_UP   = 0x00U;
inline constexpr auto LL_TIM_COUNTERMODE_DOWN = 0x10U;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage) Feature selection is evaluated by the preprocessor.
#define LL_TIM_COUNTERMODE_CENTER_UP_DOWN 0x60U
inline constexpr auto LL_TIM_CLOCKDIVISION_DIV1 = 0x00U;
inline constexpr auto LL_TIM_OCMODE_PWM1        = 0x60U;
#define LL_TIM_OCSTATE_ENABLE TIM_CCER_CC1E
inline constexpr auto LL_TIM_OCPOLARITY_HIGH = 0x00U;
#define LL_TIM_OCPOLARITY_LOW TIM_CCER_CC1P

inline unsigned ll_channel_index(const std::uint32_t channel)
{
    if (channel == LL_TIM_CHANNEL_CH1)
    {
        return 0U;
    }
    if (channel == LL_TIM_CHANNEL_CH2)
    {
        return 1U;
    }
    return channel == LL_TIM_CHANNEL_CH3 ? 2U : 3U;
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
    tim->CCER            = tim->CCER & ~((TIM_CCER_CC1E | TIM_CCER_CC1P) << shift);
    tim->CCER            = tim->CCER | ((init->OCState | init->OCPolarity) << shift);
    fake::write_ccr(ll_channel_index(channel), tim, init->CompareValue);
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
    fake::write_ccr(0U, tim, value);
}
inline void LL_TIM_OC_SetCompareCH2(TIM_TypeDef* tim, const std::uint32_t value)
{
    fake::write_ccr(1U, tim, value);
}
inline void LL_TIM_OC_SetCompareCH3(TIM_TypeDef* tim, const std::uint32_t value)
{
    fake::write_ccr(2U, tim, value);
}
inline void LL_TIM_OC_SetCompareCH4(TIM_TypeDef* tim, const std::uint32_t value)
{
    fake::write_ccr(3U, tim, value);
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
enum HAL_StatusTypeDef : std::uint8_t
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
    TIM_TypeDef*         Instance;
    TIM_Base_InitTypeDef Init;
};
struct TIM_OC_InitTypeDef
{
    std::uint32_t OCMode, Pulse, OCPolarity, OCNPolarity, OCFastMode, OCIdleState, OCNIdleState;
};
inline constexpr auto TIM_CHANNEL_1                  = 0x0U;
inline constexpr auto TIM_CHANNEL_2                  = 0x4U;
inline constexpr auto TIM_CHANNEL_3                  = 0x8U;
inline constexpr auto TIM_CHANNEL_4                  = 0xCU;
inline constexpr auto TIM_COUNTERMODE_UP             = 0x00U;
inline constexpr auto TIM_COUNTERMODE_DOWN           = 0x10U;
inline constexpr auto TIM_CLOCKDIVISION_DIV1         = 0x00U;
inline constexpr auto TIM_AUTORELOAD_PRELOAD_DISABLE = 0x00U;
inline constexpr auto TIM_OCMODE_PWM1                = 0x60U;
inline constexpr auto TIM_OCPOLARITY_HIGH            = 0x00U;
#define TIM_OCPOLARITY_LOW TIM_CCER_CC1P
inline constexpr auto TIM_OCFAST_DISABLE = 0x00U;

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
    fake::write_ccr(channel / 4U, htim->Instance, config->Pulse);
    return HAL_OK;
}
inline HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef* htim, const std::uint32_t channel)
{
    htim->Instance->CCER = htim->Instance->CCER | (TIM_CCER_CC1E << channel);
    if (IS_TIM_BREAK_INSTANCE(htim->Instance))
    {
        htim->Instance->BDTR = htim->Instance->BDTR | TIM_BDTR_MOE;
    }
    htim->Instance->CR1 = htim->Instance->CR1 | TIM_CR1_CEN;
    return HAL_OK;
}
inline HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef* htim, const std::uint32_t channel)
{
    htim->Instance->CCER = htim->Instance->CCER & ~(TIM_CCER_CC1E << channel);
    if ((htim->Instance->CCER & fake::all_output_enables) == 0U)
    {
        if (IS_TIM_BREAK_INSTANCE(htim->Instance))
        {
            htim->Instance->BDTR = htim->Instance->BDTR & ~TIM_BDTR_MOE;
        }
        htim->Instance->CR1 = htim->Instance->CR1 & ~TIM_CR1_CEN;
    }
    return HAL_OK;
}
// Match the SDK
// macro interface used by the driver.
// NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,cppcoreguidelines-macro-usage)
#define __HAL_TIM_SET_COMPARE(HANDLE, CHANNEL, COMPARE) fake::write_ccr((CHANNEL) / 4U, (HANDLE)->Instance, (COMPARE))
// NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,cppcoreguidelines-macro-usage) Generate the
// SDK-specific names through token pasting.
#define __HAL_TIM_SET_AUTORELOAD(HANDLE, AUTORELOAD) \
    ((HANDLE)->Instance->ARR = (AUTORELOAD) & fake::width_mask((HANDLE)->Instance))
// NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,cppcoreguidelines-macro-usage)
// NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,cppcoreguidelines-macro-usage) Match the SDK
// macro interface used by the driver.
#define __HAL_TIM_GET_AUTORELOAD(HANDLE) ((HANDLE)->Instance->ARR)
#define __HAL_TIM_GET_COUNTER(HANDLE) ((HANDLE)->Instance->CNT)
#define __HAL_TIM_SET_COUNTER(HANDLE, COUNTER) ((HANDLE)->Instance->CNT = (COUNTER))
// NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,cppcoreguidelines-macro-usage)

#include "microhal/backends/stm32/hal/traits.hpp"
#include "microhal/backends/stm32/ll/traits.hpp"
#include "microhal/pwm/pwm.hpp"
#include "microhal/timers/timer.hpp"

namespace
{
using microhal::pwm_polarity;
using microhal::status;

// TIM2: 32-bit counter. 84 MHz at 1 Hz needs an 84'000'000-tick period (the reviewer's overflow example).
struct tim2_binding final
{
    static constexpr std::uintptr_t base_address{TIM2_BASE};
    static constexpr std::uint32_t  timer_clock_hz{84'000'000U};
    static constexpr std::uint32_t  period_max{0xFFFF'FFFFU};
};
// TIM3: 16-bit counter with a 65'536-tick period, so a full-duty compare (65'536) does not fit in CCR.
struct tim3_binding final
{
    static constexpr std::uintptr_t base_address{TIM3_BASE};
    static constexpr std::uint32_t  timer_clock_hz{65'536'000U};
    static constexpr std::uint32_t  period_max{65'536U};
};
// TIM1: advanced-control timer whose outputs are gated by BDTR.MOE.
struct tim1_binding final
{
    static constexpr std::uintptr_t base_address{TIM1_BASE};
    static constexpr std::uint32_t  timer_clock_hz{72'000'000U};
};

using tim2_ch1 = microhal::pwm::pwm_config<2U, 1U, 1U, pwm_polarity::active_high, false, tim2_binding>;
using tim3_ch1 = microhal::pwm::pwm_config<3U, 1U, 1'000U, pwm_polarity::active_high, false, tim3_binding>;
using tim1_ch1 = microhal::pwm::pwm_config<1U, 1U, 1'000U, pwm_polarity::active_high, false, tim1_binding>;
using tim1_ch2 = microhal::pwm::pwm_config<1U, 2U, 1'000U, pwm_polarity::active_high, false, tim1_binding>;
static_assert(tim2_ch1::period == 84'000'000U && tim3_ch1::period == 65'536U && tim1_ch1::period == 36'000U);

template<typename Backend, typename Config>
using pwm = microhal::pwm::output<Backend, Config>;
using ll  = microhal::stm32_ll_tag;
using hal = microhal::stm32_hal_tag;

constexpr std::uintptr_t register_window_base{TIM2_BASE};
constexpr std::size_t    register_window_size{0x2'0000U};

// The fixture and its context-free callbacks share
// this state.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
int failures{};

void expect(const bool condition, const char* what)
{
    if (!condition)
    {
        std::cout << "FAIL: " << what << '\n';
        ++failures;
    }
}

bool map_registers()
{
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#if defined(MAP_FIXED_NOREPLACE)
    flags |= MAP_FIXED_NOREPLACE;
#endif
    // the fake must live at the fixed STM32 TIM addresses.
    // NOLINTNEXTLINE(performance-no-int-to-ptr,cppcoreguidelines-pro-type-reinterpret-cast)
    void* const wanted = reinterpret_cast<void*>(register_window_base);
    void* const mapped = mmap(wanted, register_window_size, PROT_READ | PROT_WRITE, flags, -1, 0);
    return mapped == wanted;
}

void reset_registers()
{
    // NOLINTNEXTLINE(performance-no-int-to-ptr,cppcoreguidelines-pro-type-reinterpret-cast)
    std::memset(reinterpret_cast<void*>(register_window_base), 0, register_window_size);
}

template<typename Backend>
void initialize_programs_timer(const char* backend)
{
    reset_registers();
    std::cout << '[' << backend << "] initialize\n";
    expect(pwm<Backend, tim2_ch1>::initialize() == status::ok, "TIM2 initialize succeeds");
    expect(TIM2->ARR == 83'999'999U, "ARR = period - 1 on a 32-bit timer");
    expect(TIM2->PSC == 0U, "prescaler programmed");
    expect(pwm<Backend, tim1_ch1>::initialize() == status::ok, "TIM1 initialize succeeds");
    expect(TIM1->ARR == 35'999U && TIM1->PSC == 1U, "TIM1 72 MHz / 1 kHz uses prescaler 2 and 36'000 ticks");
}

template<typename Backend>
void wide_period_duty_does_not_overflow(const char* backend)
{
    reset_registers();
    std::cout << '[' << backend << "] 32-bit duty\n";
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

template<typename Backend>
void sixteen_bit_full_duty_saturates(const char* backend)
{
    reset_registers();
    std::cout << '[' << backend << "] 16-bit full duty\n";
    expect(pwm<Backend, tim3_ch1>::initialize() == status::ok, "TIM3 initialize succeeds");
    expect(TIM3->ARR == 65'535U, "65'536-tick period fills the 16-bit ARR");
    expect(pwm<Backend, tim3_ch1>::set_duty_cycle(1'000U) == status::ok, "100% duty accepted");
    expect(TIM3->CCR1 == 65'535U, "full duty saturates instead of wrapping to 0");
    expect(pwm<Backend, tim3_ch1>::set_duty_cycle(500U) == status::ok, "50% duty accepted");
    expect(TIM3->CCR1 == 32'768U, "half of 65'536 ticks");
}

template<typename Backend>
void advanced_timer_outputs_and_shared_counter(const char* backend)
{
    reset_registers();
    std::cout << '[' << backend << "] start/stop\n";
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

// ---- Timer capture/compare ----
template<std::uintptr_t Base>
struct cc_binding final
{
    static constexpr std::uintptr_t base_address{Base};
};
template<std::uintptr_t Base, microhal::timer_counter_mode Mode = microhal::timer_counter_mode::up>
struct cc_timer final
{
    using binding = cc_binding<Base>;
    static constexpr std::uint32_t                clock_hz{1'000'000U};
    static constexpr std::uint32_t                prescaler{0U};
    static constexpr std::uint32_t                period{1'000U};
    static constexpr microhal::timer_counter_mode counter_mode{Mode};
    static constexpr microhal::timer_clock_source clock_source{microhal::timer_clock_source::internal};
    static constexpr bool                         enable_dma{false};
    static constexpr bool                         enable_interrupts{true};
};
using cc_tim2      = cc_timer<TIM2_BASE>;
using cc_tim3      = cc_timer<TIM3_BASE>;
using cc_tim2_down = cc_timer<TIM2_BASE, microhal::timer_counter_mode::down>;
// Never initialized through HAL, so its HAL handle has no instance.
using cc_tim1_uninitialized = cc_timer<TIM1_BASE>;

using capture_ch1             = microhal::timers::channel_config<1U, true, false>;
using compare_ch2             = microhal::timers::channel_config<2U, false, true>;
using capture_and_compare_ch2 = microhal::timers::channel_config<2U, true, true>;
using neither_ch2             = microhal::timers::channel_config<2U, false, false>;
using capture_ch3             = microhal::timers::channel_config<3U, true, false>;
template<microhal::timer_capture_edge Edge>
struct edge_capture final
{
    static constexpr std::uint8_t channel_index{Edge == microhal::timer_capture_edge::falling ? 3U : 4U};
    static constexpr bool         enable_capture{true};
    static constexpr bool         enable_compare{false};
    static constexpr microhal::timer_capture_edge capture_edge{Edge};
};
struct compare_at_300_ch4 final
{
    static constexpr std::uint8_t  channel_index{4U};
    static constexpr bool          enable_capture{false};
    static constexpr bool          enable_compare{true};
    static constexpr std::uint32_t compare_ticks{300U};
};

template<typename Backend, typename Config>
using timer = microhal::timers::timer<Backend, Config>;

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The fixture and its context-free callbacks share this
// state.
int           events{};
status        last_event{status::error};
std::uint32_t rearm_ticks{};
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void count_event() noexcept
{
    ++events;
}
template<typename Backend>
void rearming_handler(const status event) noexcept
{
    ++events;
    last_event = event;
    if (rearm_ticks != 0U)
    {
        (void)timer<Backend, cc_tim2>::template set_compare<compare_ch2>(rearm_ticks);
    }
}

template<typename Backend>
void one_shot_compare(const char* backend)
{
    using tim = timer<Backend, cc_tim2>;
    reset_registers();
    std::cout << '[' << backend << "] one-shot compare\n";
    events      = 0;
    rearm_ticks = 0U;
    expect(tim::initialize() == status::ok && TIM2->ARR == 999U, "TIM2 1000-tick period");
    expect(tim::template set_compare<compare_ch2>(200U) == status::invalid_argument, "set_compare before enable");
    TIM2->CCMR1 = 0x0101'7878U;
    expect(tim::template enable_capture_compare<compare_ch2, &rearming_handler<Backend>>() == status::ok,
           "compare channel enabled");
    expect(TIM2->CCMR1 == 0x0001'0078U, "CH2 frozen output mode clears OC2M and OC2M_3, CH1 untouched");
    expect((TIM2->CCER & TIM_CCER_CC2E) == 0U, "compare drives no output pin");
    expect((TIM2->DIER & (TIM_DIER_CC1IE << 1U)) == 0U, "no compare armed without compare_ticks");
    expect(tim::template enable_capture_compare<compare_ch2, &rearming_handler<Backend>>() == status::busy,
           "second enable of an owned channel is busy");

    TIM2->CNT = 100U;
    expect(tim::template set_compare<compare_ch2>(200U) == status::ok, "100 ticks ahead arms");
    expect(TIM2->CCR2 == 200U && (TIM2->DIER & (TIM_DIER_CC1IE << 1U)) != 0U, "CCR2 written and CC2IE set");
    fake::advance_to(TIM2, 150U);
    expect(tim::handle_interrupt() == status::ok && events == 0, "no event before the match");
    fake::advance_to(TIM2, 200U);
    expect(tim::handle_interrupt() == status::ok && events == 1 && last_event == status::ok, "match delivered once");
    expect((TIM2->DIER & (TIM_DIER_CC1IE << 1U)) == 0U && (TIM2->SR & (TIM_SR_CC1IF << 1U)) == 0U,
           "one-shot disarms and clears CC2IF");
    fake::advance_to(TIM2, 200U);
    expect(tim::handle_interrupt() == status::ok && events == 1, "a second match after the one-shot is not delivered");

    expect(tim::template set_compare<compare_ch2>(200U) == status::timeout, "ticks equal to the counter time out");
    expect(tim::template set_compare<compare_ch2>(100U) == status::timeout, "ticks behind the counter time out");
    expect((TIM2->DIER & (TIM_DIER_CC1IE << 1U)) == 0U, "a timed-out compare stays disarmed");
    expect(tim::template set_compare<compare_ch2>(701U) == status::timeout, "501 ticks ahead exceeds half a wrap");
    expect(tim::template set_compare<compare_ch2>(700U) == status::ok, "exactly half a wrap ahead arms");
    expect(tim::template set_compare<compare_ch2>(1'000U) == status::invalid_argument, "ticks above ARR rejected");
    TIM2->CNT = 900U;
    expect(tim::template set_compare<compare_ch2>(100U) == status::ok, "compare across the counter wrap arms");

    rearm_ticks = 400U;
    fake::advance_to(TIM2, 100U);
    expect(tim::handle_interrupt() == status::ok && events == 2, "wrapped match delivered");
    expect(TIM2->CCR2 == 400U && (TIM2->DIER & (TIM_DIER_CC1IE << 1U)) != 0U, "handler re-armed the compare");
    rearm_ticks = 0U;

    expect(tim::set_period(1'000U) == status::ok && (TIM2->DIER & (TIM_DIER_CC1IE << 1U)) == 0U,
           "set_period cancels an armed compare");
    fake::advance_to(TIM2, 400U);
    expect(tim::handle_interrupt() == status::ok && events == 2, "a cancelled compare is not delivered");
    TIM2->CNT = 300U;
    expect(tim::template set_compare<compare_ch2>(400U) == status::ok, "the channel stays owned after set_period");

    TIM2->DIER     = TIM2->DIER | (TIM_DIER_CC1IE << 3U);
    TIM2->SR.value = TIM2->SR.value | (TIM_SR_CC1IF << 3U) | (1UL << 0U);
    expect(tim::handle_interrupt() == status::ok && events == 2, "flags of channels not owned are ignored");
    expect((TIM2->SR & ((TIM_SR_CC1IF << 3U) | (1UL << 0U))) == ((TIM_SR_CC1IF << 3U) | (1UL << 0U)),
           "flags of channels not owned are left pending");

    expect(tim::template disable_capture_compare<compare_ch2>() == status::ok, "compare disabled");
    expect((TIM2->DIER & (TIM_DIER_CC1IE << 1U)) == 0U, "disable masks CC2IE");
    expect(tim::template set_compare<compare_ch2>(500U) == status::invalid_argument, "set_compare after disable");
    expect(tim::template disable_capture_compare<compare_ch2>() == status::ok, "disabling twice succeeds");
}

template<typename Backend>
void rearm_pending_channel()
{
    using tim = timer<Backend, cc_tim2>;
    reset_registers();
    events = 0;
    expect(tim::initialize() == status::ok, "TIM2 initialized");
    expect(tim::template enable_capture_compare<capture_ch1, &rearming_handler<Backend>>() == status::ok,
           "CH1 capture re-arms CH2");
    expect(tim::template enable_capture_compare<compare_ch2, &count_event>() == status::ok, "CH2 compare enabled");
    expect(tim::template set_compare<compare_ch2>(100U) == status::ok, "CH2 armed");

    fake::advance_to(TIM2, 100U);
    fake::capture(TIM2, 1U, 100U);
    rearm_ticks = 200U;
    expect(tim::handle_interrupt() == status::ok && events == 1, "CH1 replaced the pending CH2 match");
    expect(TIM2->CCR2 == 200U && (TIM2->DIER & (TIM_DIER_CC1IE << 1U)) != 0U, "the new CH2 match stays armed");
    fake::advance_to(TIM2, 200U);
    expect(tim::handle_interrupt() == status::ok && events == 2, "the replacement match fires at its deadline");
    rearm_ticks = 0U;
    expect(tim::template disable_capture_compare<capture_ch1>() == status::ok, "CH1 freed");
    expect(tim::template disable_capture_compare<compare_ch2>() == status::ok, "CH2 freed");
}

template<typename Backend>
void shared_compare_ownership()
{
    using owner = timer<Backend, cc_tim2>;
    using other_config =
        microhal::timers::timer_config<2U, 1'000'000U, microhal::timer_counter_mode::up,
                                       microhal::timer_clock_source::internal, false, true, 1U, 1'000U, tim2_binding>;
    using other = timer<Backend, other_config>;
    reset_registers();
    events = 0;
    expect(owner::initialize() == status::ok && other::initialize() == status::ok, "two bindings for TIM2");
    using output_config = microhal::pwm::pwm_config<2U, 2U, 1000U, pwm_polarity::active_high, false, tim2_binding>;
    using output        = pwm<std::conditional_t<std::is_same_v<Backend, hal>, ll, hal>, output_config>;
    expect(output::initialize() == status::ok && output::stop() == status::ok,
           "configure PWM before compare claims CH2");
    expect(owner::template enable_capture_compare<compare_ch2, &count_event>() == status::ok, "CH2 claimed");
    expect(owner::template set_compare<compare_ch2>(100U) == status::ok, "owner arms CH2");
    const auto mode    = TIM2->CCMR1;
    const auto enables = TIM2->CCER;
    expect(output::initialize() != status::ok && output::start() != status::ok,
           "PWM cannot configure or start a claimed channel");
    expect(output::set_duty_cycle(500U) != status::ok && output::stop() != status::ok,
           "PWM cannot modify a claimed channel");
    expect(TIM2->CCMR1 == mode && TIM2->CCER == enables && TIM2->CCR2 == 100U, "compare registers unchanged");
    expect(other::template enable_capture_compare<compare_ch2, &count_event>() == status::busy,
           "another configuration cannot claim the same compare");
    expect(other::template set_compare<compare_ch2>(200U) == status::invalid_argument, "non-owner cannot re-arm CH2");
    expect(other::template disable_capture_compare<compare_ch2>() == status::ok, "non-owner disable is a no-op");
    fake::advance_to(TIM2, 100U);
    expect(owner::handle_interrupt() == status::ok && events == 1, "original alarm remains intact");
    expect(owner::template set_compare<compare_ch2>(200U) == status::ok, "owner re-arms CH2");
    expect(other::set_period(500U) == status::ok && TIM2->ARR == 499U, "alias changes the counter period");
    fake::advance_to(TIM2, 200U);
    expect(owner::handle_interrupt() == status::ok && events == 1, "period change cancels all TIM2 compares");
    expect(owner::template set_compare<compare_ch2>(300U) == status::ok, "period change preserves the claim");
    expect(owner::template disable_capture_compare<compare_ch2>() == status::ok, "owner releases CH2");
    expect(other::template enable_capture_compare<compare_ch2, &count_event>() == status::ok, "CH2 can be reclaimed");
    expect(other::template disable_capture_compare<compare_ch2>() == status::ok, "CH2 released");
    expect(output::initialize() == status::ok && output::start() == status::ok && output::stop() == status::ok,
           "PWM can reclaim released CH2");
}

template<typename Backend>
void input_capture(const char* backend)
{
    using tim     = timer<Backend, cc_tim2>;
    using falling = edge_capture<microhal::timer_capture_edge::falling>;
    using both    = edge_capture<microhal::timer_capture_edge::both>;
    reset_registers();
    std::cout << '[' << backend << "] input capture\n";
    events = 0;
    expect(tim::initialize() == status::ok, "TIM2 initialized");
    TIM2->CCER           = TIM_CCER_CC1P | TIM_CCER_CC1NP;
    TIM2->CCMR1          = 0x7878U;
    fake::edge_on_enable = true;
    expect(tim::template enable_capture_compare<capture_ch1, &count_event>() == status::ok, "capture enabled");
    expect(TIM2->CCMR1 == 0x7801U, "CC1S selects TI1 with no filter or prescaler");
    expect(TIM2->CCER == TIM_CCER_CC1E, "rising edge, capture enabled");
    expect((TIM2->DIER & TIM_DIER_CC1IE) != 0U, "CC1IE set");
    expect(tim::template capture_value<capture_ch1>().value_or(1U) == 0U, "no capture latched yet");

    expect(tim::handle_interrupt() == status::ok && events == 1, "edge at the instant CC1E is set is delivered");
    expect(tim::template capture_value<capture_ch1>().value_or(0U) == 1'234U, "capture latched");
    expect((TIM2->SR & TIM_SR_CC1IF) == 0U, "reading CCR1 cleared CC1IF");
    fake::capture(TIM2, 1U, 1'500U);
    fake::capture(TIM2, 1U, 1'600U);
    expect((TIM2->SR & TIM_SR_CC1OF) != 0U, "overcapture raised");
    expect(tim::handle_interrupt() == status::ok && events == 2, "overcaptured event delivered once");
    expect(tim::template capture_value<capture_ch1>().value_or(0U) == 1'600U, "latest capture latched");
    expect((TIM2->SR & (TIM_SR_CC1IF | TIM_SR_CC1OF)) == 0U, "CC1IF and CC1OF cleared");

    expect(tim::template enable_capture_compare<falling, &count_event>() == status::ok, "falling edge on CH3");
    expect((TIM2->CCER & (0xFUL << 8U)) == ((TIM_CCER_CC1E | TIM_CCER_CC1P) << 8U), "CC3P set, CC3NP clear");
    expect(tim::template enable_capture_compare<both, &count_event>() == status::ok, "both edges on CH4");
    expect((TIM2->CCER & (0xFUL << 12U)) == ((TIM_CCER_CC1E | TIM_CCER_CC1P | TIM_CCER_CC1NP) << 12U),
           "CC4P and CC4NP set");
    expect(tim::template disable_capture_compare<falling>() == status::ok &&
               tim::template disable_capture_compare<both>() == status::ok,
           "edge captures disabled");

    expect(tim::template disable_capture_compare<capture_ch1>() == status::ok, "capture disabled");
    expect((TIM2->CCER & TIM_CCER_CC1E) == 0U && (TIM2->DIER & TIM_DIER_CC1IE) == 0U, "CC1E and CC1IE cleared");
    fake::write_ccr(0U, TIM2, 77U);
    expect(tim::template capture_value<capture_ch1>().value_or(0U) == 77U, "raw CCR1 read after disable");
    fake::capture(TIM2, 1U, 88U);
    expect(tim::handle_interrupt() == status::ok && events == 2, "no event after disable");
}

template<typename Backend>
void capture_compare_rejections(const char* backend)
{
    reset_registers();
    std::cout << '[' << backend << "] capture/compare rejections\n";
    events = 0;
    expect(timer<Backend, cc_tim2>::initialize() == status::ok, "TIM2 initialized");
    expect(timer<Backend, cc_tim2>::template enable_capture_compare<capture_and_compare_ch2, &count_event>() ==
               status::unsupported,
           "capture and compare on one channel");
    expect(timer<Backend, cc_tim2>::template enable_capture_compare<neither_ch2, &count_event>() == status::unsupported,
           "neither capture nor compare");
    expect(timer<Backend, cc_tim2_down>::template enable_capture_compare<compare_ch2, &count_event>() ==
               status::unsupported,
           "compare on a down-counting timer");
    TIM2->CCER = TIM_CCER_CC2E;
    expect(timer<Backend, cc_tim2>::template enable_capture_compare<compare_ch2, &count_event>() == status::busy,
           "channel already driven by PWM");
    TIM2->CCER  = TIM_CCER_CC2NE;
    TIM2->CCMR1 = 0x7800U;
    expect(timer<Backend, cc_tim2>::template enable_capture_compare<compare_ch2, &count_event>() == status::busy,
           "the complementary PWM output alone owns CH2");
    expect(TIM2->CCER == TIM_CCER_CC2NE && TIM2->CCMR1 == 0x7800U, "complementary PWM is untouched");
    TIM2->CCER = 0U;

    expect(timer<Backend, cc_tim3>::initialize() == status::ok, "TIM3 initialized");
    expect(timer<Backend, cc_tim3>::template enable_capture_compare<capture_ch3, &count_event>() ==
               status::invalid_argument,
           "channel absent on the instance");

    TIM2->CNT = 100U;
    expect(timer<Backend, cc_tim2>::template enable_capture_compare<compare_at_300_ch4, &count_event>() == status::ok,
           "compare_ticks arms on enable");
    expect(TIM2->CCR4 == 300U && (TIM2->DIER & (TIM_DIER_CC1IE << 3U)) != 0U, "CH4 armed at 300");
    expect(timer<Backend, cc_tim2>::template disable_capture_compare<compare_at_300_ch4>() == status::ok, "CH4 freed");
    TIM2->CNT = 400U;
    expect(timer<Backend, cc_tim2>::template enable_capture_compare<compare_at_300_ch4, &count_event>() ==
               status::timeout,
           "compare_ticks behind the counter fails the enable");
    expect(timer<Backend, cc_tim2>::template set_compare<compare_at_300_ch4>(500U) == status::invalid_argument,
           "a failed enable releases the channel");

    if constexpr (std::is_same_v<Backend, hal>)
    {
        expect(timer<Backend, cc_tim1_uninitialized>::template enable_capture_compare<capture_ch1, &count_event>() ==
                   status::error,
               "HAL enable before initialize");
        expect(timer<Backend, cc_tim1_uninitialized>::handle_interrupt() == status::error,
               "HAL handle_interrupt before initialize");
    }
}

template<typename Backend>
void run(const char* backend)
{
    initialize_programs_timer<Backend>(backend);
    wide_period_duty_does_not_overflow<Backend>(backend);
    sixteen_bit_full_duty_saturates<Backend>(backend);
    advanced_timer_outputs_and_shared_counter<Backend>(backend);
    one_shot_compare<Backend>(backend);
    rearm_pending_channel<Backend>();
    shared_compare_ownership<Backend>();
    input_capture<Backend>(backend);
    capture_compare_rejections<Backend>(backend);
}
}  // namespace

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
    {
        std::puts("stm32_pwm_backend: all PWM and timer capture/compare checks passed");
    }
    return failures == 0 ? 0 : 1;
}
