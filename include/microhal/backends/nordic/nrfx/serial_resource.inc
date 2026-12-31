// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/** @file
 * @brief Nordic nrfx serial-resource ownership helpers.
 */
// Serial personalities on the same register block must not be enabled together.
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables) The SDK callbacks share this peripheral state with
// the foreground driver.
inline std::array<std::atomic<std::uintptr_t>, 32U> serial_resources{};
inline std::atomic_flag                             serial_resource_lock = ATOMIC_FLAG_INIT;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
/// @brief Attempts to claim the serial transfer resource.
inline status serial_claim(const void* peripheral, std::uintptr_t owner) noexcept
{
    // Never spin: an interrupt may preempt another initialization on this core.
    if (serial_resource_lock.test_and_set(std::memory_order_acquire))
    {
        return status::busy;
    }
    struct unlock
    {
        unlock() noexcept                = default;
        unlock(const unlock&)            = delete;
        unlock& operator=(const unlock&) = delete;
        unlock(unlock&&)                 = delete;
        unlock& operator=(unlock&&)      = delete;

        /// @brief Releases resources owned by this guard when it is destroyed.
        ~unlock() { serial_resource_lock.clear(std::memory_order_release); }
    } guard;
    // The register interface encodes pointers as numeric
    // addresses.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto address = reinterpret_cast<std::uintptr_t>(peripheral);
    for (auto& resource : serial_resources)
    {
        if ((resource.load(std::memory_order_acquire) & ~std::uintptr_t{7U}) == address)
        {
            return status::busy;
        }
    }
    for (auto& resource : serial_resources)
    {
        std::uintptr_t empty = 0U;
        if (resource.compare_exchange_strong(empty, address | owner, std::memory_order_acq_rel))
        {
            return status::ok;
        }
    }
    return status::busy;
}
/// @brief Releases the claimed serial resource.
inline void serial_release(const void* peripheral, std::uintptr_t owner) noexcept
{
    // The register interface encodes pointers as numeric
    // addresses.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto token = reinterpret_cast<std::uintptr_t>(peripheral) | owner;
    for (auto& resource : serial_resources)
    {
        auto expected = token;
        if (resource.compare_exchange_strong(expected, 0U, std::memory_order_acq_rel))
        {
            return;
        }
    }
}
/// @brief Initializes the selected serial resource.
template<typename Initialize>
status serial_initialize(const void* peripheral, std::uintptr_t owner, Initialize initialize) noexcept
{
    const auto claimed = serial_claim(peripheral, owner);
    if (claimed != status::ok)
    {
        return claimed;
    }
    const auto result = driver_result(initialize());
    if (result != status::ok)
    {
        serial_release(peripheral, owner);
    }
    return result;
}
