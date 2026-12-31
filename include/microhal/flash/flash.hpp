// SPDX-FileCopyrightText: 2026 James Baldwin
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flash.hpp
 * @brief microHAL source header for this module.
 * @details Contains compile-time configuration and API surface used by microHAL consumers.
 */

#pragma once

#ifndef MICROHAL_FLASH_FLASH_HPP
#define MICROHAL_FLASH_FLASH_HPP

#include <functional>
#include <span>

#include "microhal/core/concepts.hpp"

namespace microhal::flash
{

/**
 * @brief Compile-time FLASH erase and program constraints.
 * @tparam ProgramAlignmentBytes Program alignment; a multiple of the backend minimum.
 * @tparam EraseSizeBytes        Erase granularity; a multiple of the backend minimum.
 * @tparam EnableDma             Reserved. No backend provides DMA flash operations, so requesting it is rejected at
 *                               compile time.
 * @tparam EnableInterrupts      Reserved. Flash operations are blocking on every backend.
 */
template<std::uint32_t ProgramAlignmentBytes, std::uint32_t EraseSizeBytes, bool EnableDma = false,
         bool EnableInterrupts = false>
struct flash_config final
{
    static constexpr std::uint32_t program_alignment_bytes{ProgramAlignmentBytes};
    static constexpr std::uint32_t erase_size_bytes{EraseSizeBytes};
    static constexpr bool          enable_dma{EnableDma};
    static constexpr bool          enable_interrupts{EnableInterrupts};
};

/**
 * @brief Zero-overhead FLASH controller facade with alignment and erase-size validation.
 */
template<typename Backend, typename Config>
    requires microhal::FlashConcept<Backend, Config>
struct controller final
{
    using backend_tag = Backend;
    using config_type = Config;

    static constexpr peripheral_kind kind{peripheral_kind::flash};

    /**
     * @brief Erases a range of flash using the configured erase-size alignment.
     * @param[in] address Starting byte address; must be erase-size aligned.
     * @param[in] bytes   Number of bytes to erase; must be nonzero and erase-size aligned.
     * @return @ref microhal::status::invalid_argument for invalid, overflowing, or inconsistent erase geometry;
     *         otherwise the backend erase status.
     */
    [[nodiscard]] static status erase(const std::uint32_t address, const std::uint32_t bytes) noexcept
    {
        if ((bytes == 0U) || ((address % Config::erase_size_bytes) != 0U) ||
            ((bytes % Config::erase_size_bytes) != 0U) || ((bytes - 1U) > (UINT32_MAX - address)))
        {
            return status::invalid_argument;
        }

        std::uint32_t remaining = bytes;
        while (remaining != 0U)
        {
            // The checked range guarantees each nonempty region starts at a representable address.
            const std::uint32_t cursor = address + (bytes - remaining);
            const auto          region = flash_api_t<Backend>::template erase_region<Config>(cursor);
            if (!region.has_value())
            {
                if ((remaining == bytes) && (region.error() == status::unsupported))
                {
                    break;
                }
                return region.error();
            }
            if ((region.value().start_address != cursor) || (region.value().size_bytes == 0U) ||
                (region.value().size_bytes > remaining))
            {
                return status::invalid_argument;
            }
            remaining -= region.value().size_bytes;
        }

        return detail::as_status([address, bytes]
                                 { return flash_api_t<Backend>::template erase<Config>(address, bytes); });
    }

    /**
     * @brief Programs bytes that satisfy the configured hardware programming unit.
     * @details Address and payload size must both be multiples of
     *          @c Config::program_alignment_bytes. This writes raw flash and does not provide
     *          erase-before-write emulation or partition protection.
     * @param[in] address Starting byte address in flash.
     * @param[in] payload Bytes to program; caller-owned storage is used for the duration of this call.
     * @return @ref microhal::status::invalid_argument for an empty payload, misalignment, or address overflow;
     *         otherwise the backend programming status.
     */
    [[nodiscard]] static status program(const std::uint32_t                 address,
                                        const std::span<const std::uint8_t> payload) noexcept
    {
        if (payload.empty() || (payload.size() > UINT32_MAX) || ((address % Config::program_alignment_bytes) != 0U) ||
            ((payload.size() % Config::program_alignment_bytes) != 0U) ||
            ((payload.size() - 1U) > (UINT32_MAX - address)))
        {
            return status::invalid_argument;
        }

        return detail::as_status([address, payload]
                                 { return flash_api_t<Backend>::template program<Config>(address, payload); });
    }

    /**
     * @brief Programs data and verifies it through the backend's read path.
     * @details The caller supplies storage so the operation does not allocate or place an
     *          unbounded temporary buffer on the stack.
     * @param[in]  address  Starting byte address in flash.
     * @param[in]  payload  Bytes to program; caller-owned storage is used for the duration of this call.
     * @param[out] readback Equal-sized, non-overlapping storage for the bytes read back.
     * @return @ref microhal::status::invalid_argument for unequal buffer sizes, overlapping buffers, or invalid program
     *         arguments; the program/read error if either operation fails; @ref microhal::status::io_error on mismatch.
     */
    [[nodiscard]] static status program_and_verify(const std::uint32_t                 address,
                                                   const std::span<const std::uint8_t> payload,
                                                   const std::span<std::uint8_t>       readback) noexcept
    {
        if (payload.size() != readback.size())
        {
            return status::invalid_argument;
        }
        if (!payload.empty())
        {
            const auto* const                    payload_end  = payload.data() + payload.size();
            const auto* const                    readback_end = readback.data() + readback.size();
            const std::less<const std::uint8_t*> less{};
            if (less(payload.data(), readback_end) && less(readback.data(), payload_end))
            {
                return status::invalid_argument;
            }
        }

        const status programmed = program(address, payload);
        if (programmed != status::ok)
        {
            return programmed;
        }

        const status read_status = read(address, readback);
        if (read_status != status::ok)
        {
            return read_status;
        }

        for (std::size_t index = 0U; index < payload.size(); ++index)
        {
            if (payload[index] != readback[index])
            {
                return status::io_error;
            }
        }
        return status::ok;
    }

    /**
     * @brief Returns the physical erase block containing @p address, when the backend can query it.
     * @details The returned region is hardware geometry, not an application partition.
     * @param[in] address Address whose containing erase block is queried.
     * @return Erase-region geometry, or the backend error (including unsupported when geometry queries are
     * unavailable).
     */
    [[nodiscard]] static result<flash_erase_region> erase_region(const std::uint32_t address) noexcept
    {
        return detail::as_result<flash_erase_region>(
            [address] { return flash_api_t<Backend>::template erase_region<Config>(address); });
    }

    /**
     * @brief Reads flash bytes into caller-provided storage.
     * @param[in]  address Starting byte address in flash.
     * @param[out] payload Destination storage; caller-owned storage is used for the duration of this call.
     * @return Backend read status.
     */
    [[nodiscard]] static status read(const std::uint32_t address, const std::span<std::uint8_t> payload) noexcept
    {
        return detail::as_status([address, payload]
                                 { return flash_api_t<Backend>::template read<Config>(address, payload); });
    }
};

}  // namespace microhal::flash

#endif  // MICROHAL_FLASH_FLASH_HPP
