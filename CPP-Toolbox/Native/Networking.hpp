#pragma once

#include "NetworkError.hpp"
#include "NetworkingNative.hpp"

namespace Networking::Platform {
	[[nodiscard]] constexpr Error map_error(const Platform::SocketError error) noexcept {
#if defined(NETWORKING_WINDOWS)
		switch (error) {
			case 0: return Error::None;
			case WSAEINVAL:
			case WSAEFAULT: return Error::InvalidArgument;
			case WSAENOTSOCK:
			case WSAENOTCONN:
			case WSAEISCONN: return Error::InvalidState;
			case WSANOTINITIALISED: return Error::InitializationFailed;
			case WSAEAFNOSUPPORT:
			case WSAEPROTONOSUPPORT: return Error::AddressFamilyNotSupported;
			case WSAEADDRINUSE: return Error::AddressInUse;
			case WSAEADDRNOTAVAIL: return Error::AddressNotAvailable;
			case WSAECONNREFUSED: return Error::ConnectionRefused;
			case WSAECONNRESET: return Error::ConnectionReset;
			case WSAECONNABORTED: return Error::ConnectionAborted;
			case WSAESHUTDOWN: return Error::ConnectionClosed;
			case WSAENETUNREACH: return Error::NetworkUnreachable;
			case WSAEHOSTUNREACH: return Error::HostUnreachable;
			case WSAETIMEDOUT: return Error::TimedOut;
			case WSAEWOULDBLOCK: return Error::WouldBlock;
			case WSAEINTR: return Error::Interrupted;
			case WSAEMSGSIZE: return Error::MessageTooLarge;
			case WSAENOBUFS:
			case WSAEMFILE: return Error::ResourceExhausted;
			case WSAEACCES: return Error::PermissionDenied;
			default: return Error::SystemError;
		}
#else
		switch (error) {
			case 0: return Error::None;
			case EINVAL:
			case EFAULT: return Error::InvalidArgument;
			case ENOTSOCK:
			case ENOTCONN:
			case EISCONN: return Error::InvalidState;
			case EAFNOSUPPORT:
			case EPROTONOSUPPORT: return Error::AddressFamilyNotSupported;
			case EADDRINUSE: return Error::AddressInUse;
			case EADDRNOTAVAIL: return Error::AddressNotAvailable;
			case ECONNREFUSED: return Error::ConnectionRefused;
			case ECONNRESET: return Error::ConnectionReset;
			case ECONNABORTED: return Error::ConnectionAborted;
			case EPIPE: return Error::ConnectionClosed;
			case ENETUNREACH: return Error::NetworkUnreachable;
			case EHOSTUNREACH: return Error::HostUnreachable;
			case ETIMEDOUT: return Error::TimedOut;
			case EAGAIN:
#if EWOULDBLOCK != EAGAIN
			case EWOULDBLOCK:
#endif
				return Error::WouldBlock;
			case EINTR: return Error::Interrupted;
			case EMSGSIZE: return Error::MessageTooLarge;
			case ENOBUFS:
			case ENOMEM:
			case EMFILE:
			case ENFILE: return Error::ResourceExhausted;
			case EACCES:
			case EPERM: return Error::PermissionDenied;
			default: return Error::SystemError;
		}
#endif
	}
}
