#pragma once

#pragma region Dependencies

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include "Networking.hpp"
#include "Runtime.hpp"
#include "SocketAddress.hpp"

#pragma endregion

namespace Networking {

	struct TransferResult {
		size_t transferred = 0;
		ErrorInfo error{};

		[[nodiscard]] constexpr bool succeeded() const noexcept {
			return !error;
		}

		[[nodiscard]] constexpr bool complete(size_t requested) const noexcept {
			return succeeded() && transferred == requested;
		}
	};

	class SocketHandle {
	protected:

		Platform::NativeSocket handle = Platform::InvalidSocket;

		explicit SocketHandle(Platform::NativeSocket socket) noexcept : handle(socket) {}

		friend class Runtime;

		void close() noexcept {
			if (handle == Platform::InvalidSocket)
				return;

			Platform::close_socket(handle);
			handle = Platform::InvalidSocket;

			Runtime::State& runtime = Runtime::singleton();
			std::lock_guard lock(runtime.mutex);

			--runtime.active_sockets;
		}

		[[nodiscard]] static constexpr int clamp_chunk_size(size_t size) noexcept {
			constexpr auto max_int = static_cast<size_t>(std::numeric_limits<int>::max());
			return static_cast<int>(std::min(size, max_int));
		}

		static constexpr int default_send_flags() noexcept {
#if defined(__linux__)
			return MSG_NOSIGNAL;
#else
			return 0;
#endif
		}

	public:

		[[nodiscard]] static SocketHandle create_socket(const int domain, const int type, const int protocol, ErrorInfo& error) noexcept {
			auto&[mutex, initialized, active_sockets] = Runtime::singleton();
			std::lock_guard lock(mutex);

			if (!initialized) {
				error = { .code = Error::InvalidState, .native_code = 0 };
				return {};
			}

			const Platform::NativeSocket socket = ::socket(domain, type, protocol);

			if (socket == Platform::InvalidSocket) {
				const Platform::SocketError err = Platform::last_error();
				error = { .code = Platform::map_error(err), .native_code = err };
				return {};
			}

			++active_sockets;
			error.clear();

			return SocketHandle(socket);
		}

#pragma region Constructors & Destructors

		constexpr SocketHandle() noexcept = default;

		SocketHandle(const SocketHandle&) = delete;
		SocketHandle& operator=(const SocketHandle&) = delete;

		SocketHandle(SocketHandle&& other) noexcept : handle(std::exchange(other.handle, Platform::InvalidSocket)) {}

		SocketHandle& operator=(SocketHandle&& other) noexcept {
			if (this != &other) {
				close();
				handle = std::exchange(other.handle, Platform::InvalidSocket);
			}

			return *this;
		}

		~SocketHandle() noexcept {
			close();
		}

#pragma endregion

#pragma region Methods

#pragma region Checks & Configuration

		[[nodiscard]] constexpr bool is_valid() const noexcept {
			return handle != Platform::InvalidSocket;
		}

		[[nodiscard]] constexpr explicit operator bool() const noexcept {
			return is_valid();
		}

		[[nodiscard]] constexpr Platform::NativeSocket native_handle() const noexcept {
			return handle;
		}

		[[nodiscard]] bool set_nonblocking(bool enabled, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { .code = Error::InvalidState, .native_code = 0 };
				return false;
			}

			if (!Platform::set_nonblocking(handle, enabled)) {
				const Platform::SocketError err = Platform::last_error();
				error = { .code = Platform::map_error(err), .native_code = err };
				return false;
			}

			error.clear();
			return true;
		}

		[[nodiscard]] bool shutdown(Platform::ShutdownMode mode, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { .code = Error::InvalidState, .native_code = 0 };
				return false;
			}

			if (!Platform::shutdown_socket(handle, mode)) {
				const Platform::SocketError err = Platform::last_error();
				error = { .code = Platform::map_error(err), .native_code = err };
				return false;
			}

			error.clear();
			return true;
		}

#pragma endregion

#pragma region Raw Transfer (Single Call)

		[[nodiscard]] TransferResult send_some(const std::span<const std::byte> data, const int flags = default_send_flags()) const noexcept {
			if (!is_valid())
				return { .transferred = 0, .error = { .code = Error::InvalidState, .native_code = 0 }};

			if (data.empty())
				return { .transferred = 0, .error = {}};

			const int chunk = clamp_chunk_size(data.size());
			const auto sent = ::send(
				handle,
				reinterpret_cast<const char*>(data.data()),
				chunk,
				flags
			);

			if (sent < 0) {
				const Platform::SocketError err = Platform::last_error();
				return { .transferred = 0, .error = { .code = Platform::map_error(err), .native_code = err }};
			}

			return { .transferred = static_cast<size_t>(sent), .error = {}};
		}

		[[nodiscard]] TransferResult receive_some(std::span<std::byte> buffer, const int flags = 0) const noexcept {
			if (!is_valid())
				return { .transferred = 0, .error = { .code = Error::InvalidState, .native_code = 0 }};

			if (buffer.empty())
				return { .transferred = 0, .error = {}};

			const int chunk = clamp_chunk_size(buffer.size());
			const auto received = ::recv(
				handle,
				reinterpret_cast<char*>(buffer.data()),
				chunk,
				flags
			);

			if (received < 0) {
				const Platform::SocketError err = Platform::last_error();
				return { .transferred = 0, .error = { .code = Platform::map_error(err), .native_code = err }};
			}

			if (received == 0) {
				// Graceful peer disconnect (EOF)
				return { 0, { Error::ConnectionClosed, 0 } };
			}

			return { static_cast<size_t>(received), {} };
		}

#pragma endregion

		#pragma region Connection & Server Lifecycle

		// Binds the socket to a local IP and port
		[[nodiscard]] bool bind(const SocketAddress& address, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { Error::InvalidState, 0 };
				return false;
			}

			if (!address.is_valid()) {
				error = { .code = Error::InvalidArgument, .native_code = 0 };
				return false;
			}

			if (::bind(handle, address.raw(), address.size()) != 0) {
				const Platform::SocketError err = Platform::last_error();
				error = { .code = Platform::map_error(err), .native_code = err };
				return false;
			}

			error.clear();
			return true;
		}

		// Marks a bound stream socket as passive to accept incoming connections
		[[nodiscard]] bool listen(int backlog, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { .code = Error::InvalidState, .native_code = 0 };
				return false;
			}

			if (::listen(handle, backlog) != 0) {
				const Platform::SocketError err = Platform::last_error();
				error = { .code = Platform::map_error(err), .native_code = err };
				return false;
			}

			error.clear();
			return true;
		}

		// Connects to a remote peer address
		// Note: On non-blocking sockets, an in-progress handshake returns false with Error::WouldBlock (or EINPROGRESS on POSIX)
		[[nodiscard]] bool connect(const SocketAddress& address, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { Error::InvalidState, 0 };
				return false;
			}

			if (!address.is_valid()) {
				error = { Error::InvalidArgument, 0 };
				return false;
			}

			if (::connect(handle, address.raw(), address.size()) != 0) {
				const Platform::SocketError err = Platform::last_error();
#if !defined(NETWORKING_WINDOWS)
				if (err == EINPROGRESS) {
					error = { Error::WouldBlock, err };
					return false;
				}
#endif
				error = { Platform::map_error(err), err };
				return false;
			}

			error.clear();
			return true;
		}

		// Accepts a pending incoming connection, returning a valid SocketHandle and populating `out_peer`
		[[nodiscard]] SocketHandle accept(SocketAddress& out_peer, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { Error::InvalidState, 0 };
				return {};
			}

			SocketAddress peer;
			Platform::SocketLength addr_len = SocketAddress::max_capacity();

			Platform::NativeSocket client = Platform::InvalidSocket;
			for (;;) {
				client = ::accept(handle, peer.raw_mutable(), &addr_len);
				if (client != Platform::InvalidSocket)
					break;

				const Platform::SocketError err = Platform::last_error();
				if (Platform::interrupted(err))
					continue;

				error = { Platform::map_error(err), err };
				return {};
			}

			// Register the newly accepted socket with Runtime so active_sockets stays accurate
			auto&[mutex, initialized, active_sockets] = Runtime::singleton();
			std::lock_guard lock(mutex);

			if (!initialized) {
				Platform::close_socket(client);
				error = { Error::InvalidState, 0 };
				return {};
			}

			++active_sockets;
			peer.set_size(addr_len);
			out_peer = peer;

			error.clear();
			return SocketHandle(client);
		}

		// Overload when the caller does not need the peer's address
		[[nodiscard]] SocketHandle accept(ErrorInfo& error) const noexcept {
			SocketAddress ignored;
			return accept(ignored, error);
		}

		// Helper to enable/disable SO_REUSEADDR (avoids AddressInUse on rapid server restarts)
		[[nodiscard]] bool set_reuse_address(bool enabled, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { Error::InvalidState, 0 };
				return false;
			}

			const int opt = enabled ? 1 : 0;
			if (::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt)) != 0) {
				const Platform::SocketError err = Platform::last_error();
				error = { Platform::map_error(err), err };
				return false;
			}

			error.clear();
			return true;
		}

		// Retrieves the local bound address (useful when binding to port 0 to get an OS-assigned ephemeral port)
		[[nodiscard]] bool local_address(SocketAddress& out_addr, ErrorInfo& error) const noexcept {
			if (!is_valid()) {
				error = { Error::InvalidState, 0 };
				return false;
			}

			SocketAddress addr;
			Platform::SocketLength addr_len = SocketAddress::max_capacity();

			if (::getsockname(handle, addr.raw_mutable(), &addr_len) != 0) {
				const Platform::SocketError err = Platform::last_error();
				error = { Platform::map_error(err), err };
				return false;
			}

			addr.set_size(addr_len);
			out_addr = addr;
			error.clear();
			return true;
		}

#pragma endregion

		
#pragma region Complete Transfer (Loop Until Done)

		[[nodiscard]] TransferResult send_all(const std::span<const std::byte> data, const int flags = default_send_flags()) noexcept {
			if (!is_valid())
				return { .transferred = 0, .error = { Error::InvalidState, 0 }};

			size_t total_sent = 0;

			while (total_sent < data.size()) {
				const TransferResult step = send_some(data.subspan(total_sent), flags);

				if (!step.succeeded()) {
					if (step.error.code == Error::Interrupted)
						continue;

					return { .transferred = total_sent, .error = step.error };
				}

				if (step.transferred == 0)
					return { .transferred = total_sent, .error = { Error::ConnectionClosed, 0 }};

				total_sent += step.transferred;
			}

			return { total_sent, {} };
		}

		[[nodiscard]] TransferResult receive_all(const std::span<std::byte> buffer, const int flags = 0) noexcept {
			if (!is_valid())
				return { .transferred = 0, .error = { .code = Error::InvalidState, .native_code = 0 }};

			size_t total_received = 0;

			while (total_received < buffer.size()) {
				const TransferResult step = receive_some(buffer.subspan(total_received), flags);

				if (!step.succeeded()) {
					if (step.error.code == Error::Interrupted)
						continue;

					return { .transferred = total_received, .error = step.error };
				}

				total_received += step.transferred;
			}

			return { .transferred = total_received, .error = {}};
		}

#pragma endregion

#pragma region Length-Prefixed Packet Framing (TCP)

		// Sends [uint16_t payload_length][payload_bytes...]
		[[nodiscard]] bool send_packet(std::span<const std::byte> payload, ErrorInfo& error) noexcept {
			if (payload.size() > std::numeric_limits<std::uint16_t>::max()) {
				error = { Error::MessageTooLarge, 0 };
				return false;
			}

			const auto length = static_cast<std::uint16_t>(payload.size());
			std::byte header[sizeof(std::uint16_t)];
			std::memcpy(header, &length, sizeof(length));

			if (const TransferResult head_res = send_all(header); !head_res.succeeded()) {
				error = head_res.error;
				return false;
			}

			if (!payload.empty()) {
				if (const TransferResult body_res = send_all(payload); !body_res.succeeded()) {
					error = body_res.error;
					return false;
				}
			}

			error.clear();
			return true;
		}

		// Reads [uint16_t payload_length] and fills `out_buffer` with the exact packet payload
		[[nodiscard]] bool receive_packet(std::vector<std::byte>& out_buffer, ErrorInfo& error, std::uint16_t max_allowed = std::numeric_limits<std::uint16_t>::max()) {
			std::byte header[sizeof(std::uint16_t)];

			if (const TransferResult head_res = receive_all(header); !head_res.succeeded()) {
				error = head_res.error;
				return false;
			}

			std::uint16_t length = 0;
			std::memcpy(&length, header, sizeof(length));

			if (length > max_allowed) {
				error = { Error::MessageTooLarge, 0 };
				return false;
			}

			out_buffer.resize(length);

			if (length > 0) {
				if (const TransferResult body_res = receive_all(out_buffer); !body_res.succeeded()) {
					error = body_res.error;
					return false;
				}
			}

			error.clear();
			return true;
		}

#pragma endregion

#pragma endregion

	};

}