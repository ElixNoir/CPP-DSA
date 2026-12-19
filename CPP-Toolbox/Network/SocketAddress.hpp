#pragma once

#pragma region Dependencies

#include "NetworkingNative.hpp"
#include "NetworkError.hpp"

#include <cstdint>
#include <cstring>
#include <string>

#pragma endregion

namespace Networking {

	class SocketAddress {
	protected:

#pragma region Properties

		sockaddr_storage storage{};
		Platform::SocketLength length = 0;

#pragma endregion

	public:

#pragma region Constructors

		constexpr SocketAddress() noexcept = default;

#pragma endregion

#pragma region Methods

		[[nodiscard]] static SocketAddress any_ipv4(const uint16_t port = 0) noexcept {
			SocketAddress addr;
			auto* sin = reinterpret_cast<sockaddr_in*>(&addr.storage);
			sin->sin_family = AF_INET;
			sin->sin_addr.s_addr = htonl(INADDR_ANY);
			sin->sin_port = htons(port);
			addr.length = sizeof(sockaddr_in);
			return addr;
		}

		[[nodiscard]] static SocketAddress loopback_ipv4(const uint16_t port = 0) noexcept {
			SocketAddress addr;
			auto* sin = reinterpret_cast<sockaddr_in*>(&addr.storage);
			sin->sin_family = AF_INET;
			sin->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			sin->sin_port = htons(port);
			addr.length = sizeof(sockaddr_in);
			return addr;
		}

		[[nodiscard]] static SocketAddress any_ipv6(const uint16_t port = 0) noexcept {
			SocketAddress addr;
			auto* sin6 = reinterpret_cast<sockaddr_in6*>(&addr.storage);
			sin6->sin6_family = AF_INET6;
			sin6->sin6_addr = in6addr_any;
			sin6->sin6_port = htons(port);
			addr.length = sizeof(sockaddr_in6);
			return addr;
		}

		[[nodiscard]] static bool parse(const char* ip_text, const uint16_t port, SocketAddress& out_addr, ErrorInfo& error) noexcept {
			if (!ip_text) {
				error = { Error::InvalidArgument, 0 };
				return false;
			}

			SocketAddress temp;

			// Try IPv4 first
			auto* sin = reinterpret_cast<sockaddr_in*>(&temp.storage);
			if (::inet_pton(AF_INET, ip_text, &sin->sin_addr) == 1) {
				sin->sin_family = AF_INET;
				sin->sin_port = htons(port);
				temp.length = sizeof(sockaddr_in);
				out_addr = temp;
				error.clear();
				return true;
			}

			// Fallback to IPv6
			auto* sin6 = reinterpret_cast<sockaddr_in6*>(&temp.storage);
			if (::inet_pton(AF_INET6, ip_text, &sin6->sin6_addr) == 1) {
				sin6->sin6_family = AF_INET6;
				sin6->sin6_port = htons(port);
				temp.length = sizeof(sockaddr_in6);
				out_addr = temp;
				error.clear();
				return true;
			}

			error = { Error::InvalidArgument, 0 };
			return false;
		}

#pragma region Accessors

		[[nodiscard]] constexpr bool is_valid() const noexcept {
			return length > 0;
		}

		[[nodiscard]] int family() const noexcept {
			return storage.ss_family;
		}

		[[nodiscard]] uint16_t port() const noexcept {
			if (storage.ss_family == AF_INET) {
				return ntohs(reinterpret_cast<const sockaddr_in*>(&storage)->sin_port);
			}
			if (storage.ss_family == AF_INET6) {
				return ntohs(reinterpret_cast<const sockaddr_in6*>(&storage)->sin6_port);
			}
			return 0;
		}

		[[nodiscard]] std::string ip_string() const {
			char buffer[INET6_ADDRSTRLEN]{};
			if (storage.ss_family == AF_INET) {
				const auto* sin = reinterpret_cast<const sockaddr_in*>(&storage);
				if (::inet_ntop(AF_INET, &sin->sin_addr, buffer, sizeof(buffer))) {
					return buffer;
				}
			} else if (storage.ss_family == AF_INET6) {
				const auto* sin6 = reinterpret_cast<const sockaddr_in6*>(&storage);
				if (::inet_ntop(AF_INET6, &sin6->sin6_addr, buffer, sizeof(buffer))) {
					return buffer;
				}
			}
			return {};
		}

		[[nodiscard]] const sockaddr* raw() const noexcept {
			return reinterpret_cast<const sockaddr*>(&storage);
		}

		[[nodiscard]] sockaddr* raw_mutable() noexcept {
			return reinterpret_cast<sockaddr*>(&storage);
		}

		[[nodiscard]] constexpr Platform::SocketLength size() const noexcept {
			return length;
		}

		[[nodiscard]] static constexpr Platform::SocketLength max_capacity() noexcept {
			return static_cast<Platform::SocketLength>(sizeof(sockaddr_storage));
		}

		constexpr void set_size(Platform::SocketLength new_length) noexcept {
			length = new_length;
		}

#pragma endregion

#pragma endregion

	};

}