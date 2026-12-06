#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <windowsx.h>
#elif defined(__linux__)
    #include <xcb/xcb.h>
    #include <cstdlib>
#else
    #error Unsupported window platform
#endif

namespace Renderer {

    template <size_t EventCapacity = 0x100>
    class Window {
    public:

#pragma region Definitions

        struct WindowConfiguration {

            const char* title = "Application";
            uint32_t width = 1280;
            uint32_t height = 720;
            int32_t x = -1;
            int32_t y = -1;
            bool always_on_top = false;
            bool decorated = true;
            bool maximized = false;
            bool resizable = true;
            bool visible = true;

        };

        enum class WindowEventType : uint8_t {

            None,
            Close,
            Resize,
            Move,
            FocusGained,
            FocusLost,
            Minimized,
            Maximized,
            Restored,
            Shown,
            Hidden,
            KeyPressed,
            KeyReleased,
            MouseButtonPressed,
            MouseButtonReleased,
            MouseMoved,
            MouseScrolled

        };

        // Platform-neutral key values are virtual-key values on Win32 and X11
        // keycodes on XCB. Translate them in NativeInput if a common key enum is needed.
        struct WindowEvent {

            WindowEventType type = WindowEventType::None;
            uint8_t _padding[3]{};
            int32_t x = 0;
            int32_t y = 0;
            int32_t data = 0;
            uint32_t width = 0;
            uint32_t height = 0;
            uint32_t key = 0;
            uint32_t modifiers = 0;
            bool repeat = false;

        };

#pragma endregion

    private:

#pragma region Properties

        std::array<WindowEvent, EventCapacity> m_events{};
        std::size_t m_event_read = 0;
        std::size_t m_event_write = 0;
        std::size_t m_event_count = 0;
        uint64_t m_dropped_events = 0;

        uint32_t m_width = 0;
        uint32_t m_height = 0;
        uint32_t m_framebuffer_width = 0;
        uint32_t m_framebuffer_height = 0;
        int32_t m_x = 0;
        int32_t m_y = 0;

        bool m_created = false;
        bool m_should_close = false;
        bool m_focused = false;
        bool m_visible = false;
        bool m_minimized = false;
        bool m_maximized = false;
        bool m_resizable = true;
        bool m_decorated = true;
        bool m_fullscreen = false;
        bool m_close_event_queued = false;

#if defined(_WIN32)
        HWND m_window = nullptr;
        HINSTANCE m_instance = nullptr;
        DWORD m_style = 0;
        DWORD m_ex_style = 0;
        DWORD m_windowed_style = 0;
        DWORD m_windowed_ex_style = 0;
        RECT m_windowed_rect{};
#elif defined(__linux__)
        xcb_connection_t* m_connection = nullptr;
        xcb_window_t m_window = XCB_WINDOW_NONE;
        xcb_atom_t m_wm_protocols = XCB_ATOM_NONE;
        xcb_atom_t m_wm_delete_window = XCB_ATOM_NONE;
        xcb_atom_t m_net_wm_name = XCB_ATOM_NONE;
        xcb_atom_t m_utf8_string = XCB_ATOM_NONE;
#endif

#pragma endregion

#pragma region Methods

        void push_event(const WindowEvent& event) noexcept {
            if (m_event_count == EventCapacity) {
                ++m_dropped_events;
                return; // Drop newest; existing event order is preserved.
            }
            m_events[m_event_write] = event;
            m_event_write = (m_event_write + 1) % EventCapacity;
            ++m_event_count;
        }

#if defined(_WIN32)
        static constexpr wchar_t WindowClassName[] = L"RendererNativeWindowClass";

        [[nodiscard]] static bool register_window_class(HINSTANCE instance) noexcept {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.style = CS_HREDRAW | CS_VREDRAW;
            wc.lpfnWndProc = &Window::window_proc;
            wc.hInstance = instance;
            wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
            wc.lpszClassName = WindowClassName;
            if (RegisterClassExW(&wc))
                return true;
            return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
        }

        [[nodiscard]] static wchar_t* utf8_to_wide(const char* text) noexcept {
            if (!text)
                text = "";
            const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
            if (length <= 0)
                return nullptr;
            auto* result = static_cast<wchar_t*>(std::malloc(static_cast<std::size_t>(length) * sizeof(wchar_t)));
            if (!result)
                return nullptr;
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, result, length)) {
                std::free(result);
                return nullptr;
            }
            return result;
        }

        static void update_size(Window& self, const uint32_t width, const uint32_t height) noexcept {
            if (self.m_width == width && self.m_height == height)
                return;

            self.m_width = width;
            self.m_height = height;
            // Win32 client dimensions are already physical pixels for the window's DPI context.
            self.m_framebuffer_width = width;
            self.m_framebuffer_height = height;
            WindowEvent event{};
            event.type = WindowEventType::Resize;
            event.width = width;
            event.height = height;
            self.push_event(event);
        }

        [[nodiscard]] static LRESULT CALLBACK window_proc(
            HWND hwnd,
            const UINT message,
            const WPARAM wparam,
            const LPARAM lparam
        ) noexcept {
            auto self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (message == WM_NCCREATE) {
                const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
                self = static_cast<Window*>(create->lpCreateParams);
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
                if (self)
                    self->m_window = hwnd;
            }
            if (!self)
                return DefWindowProcW(hwnd, message, wparam, lparam);

            WindowEvent event{};
            switch (message) {
                case WM_CLOSE:
                    self->m_should_close = true;
                    if (!self->m_close_event_queued) {
                        event.type = WindowEventType::Close;
                        self->push_event(event);
                        self->m_close_event_queued = true;
                    }
                    return 0;
                case WM_DESTROY:
                    self->m_window = nullptr;
                    return 0;
                case WM_SIZE: {
                    const auto width = static_cast<uint32_t>(LOWORD(lparam));
                    const auto height = static_cast<uint32_t>(HIWORD(lparam));
                    update_size(*self, width, height);
                    const bool was_minimized = self->m_minimized;
                    self->m_minimized = (wparam == SIZE_MINIMIZED);
                    self->m_maximized = (wparam == SIZE_MAXIMIZED);
                    if (self->m_minimized && !was_minimized) {
                        event.type = WindowEventType::Minimized;
                        self->push_event(event);
                    } else if (self->m_maximized) {
                        event.type = WindowEventType::Maximized;
                        self->push_event(event);
                    } else if (was_minimized || wparam == SIZE_RESTORED) {
                        event.type = WindowEventType::Restored;
                        self->push_event(event);
                    }
                    return 0;
                }
                case WM_MOVE:
                    self->m_x = static_cast<int16_t>(LOWORD(lparam));
                    self->m_y = static_cast<int16_t>(HIWORD(lparam));
                    event.type = WindowEventType::Move;
                    event.x = self->m_x;
                    event.y = self->m_y;
                    self->push_event(event);
                    return 0;
                case WM_SETFOCUS:
                    self->m_focused = true;
                    event.type = WindowEventType::FocusGained;
                    self->push_event(event);
                    return 0;
                case WM_KILLFOCUS:
                    self->m_focused = false;
                    event.type = WindowEventType::FocusLost;
                    self->push_event(event);
                    return 0;
                case WM_SHOWWINDOW:
                    self->m_visible = wparam != FALSE;
                    event.type = self->m_visible ? WindowEventType::Shown : WindowEventType::Hidden;
                    self->push_event(event);
                    return 0;
                case WM_KEYDOWN:
                case WM_SYSKEYDOWN:
                case WM_KEYUP:
                case WM_SYSKEYUP:
                    event.type = (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
                        ? WindowEventType::KeyPressed : WindowEventType::KeyReleased;
                    event.key = static_cast<uint32_t>(wparam);
                    event.repeat = (lparam & (1LL << 30)) != 0;
                    event.modifiers = (GetKeyState(VK_SHIFT) < 0 ? 1u : 0u)
                                    | (GetKeyState(VK_CONTROL) < 0 ? 2u : 0u)
                                    | (GetKeyState(VK_MENU) < 0 ? 4u : 0u)
                                    | (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0 ? 8u : 0u);
                    self->push_event(event);
                    return 0;
                case WM_MOUSEMOVE:
                    event.type = WindowEventType::MouseMoved;
                    event.x = GET_X_LPARAM(lparam);
                    event.y = GET_Y_LPARAM(lparam);
                    self->push_event(event);
                    return 0;
                case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
                case WM_XBUTTONDOWN:
                case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
                case WM_XBUTTONUP: {
                    const bool pressed = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN
                        || message == WM_MBUTTONDOWN || message == WM_XBUTTONDOWN;
                    event.type = pressed ? WindowEventType::MouseButtonPressed : WindowEventType::MouseButtonReleased;
                    event.data = message == WM_LBUTTONDOWN || message == WM_LBUTTONUP ? 1
                        : message == WM_RBUTTONDOWN || message == WM_RBUTTONUP ? 2
                        : message == WM_MBUTTONDOWN || message == WM_MBUTTONUP ? 3
                        : (GET_XBUTTON_WPARAM(wparam) == XBUTTON1 ? 4 : 5);
                    event.x = GET_X_LPARAM(lparam);
                    event.y = GET_Y_LPARAM(lparam);
                    self->push_event(event);
                    if (message == WM_XBUTTONDOWN || message == WM_XBUTTONUP)
                        return TRUE;
                    return 0;
                }
                case WM_MOUSEWHEEL:
                case WM_MOUSEHWHEEL:
                    event.type = WindowEventType::MouseScrolled;
                    event.data = GET_WHEEL_DELTA_WPARAM(wparam);
                    event.x = GET_X_LPARAM(lparam);
                    event.y = GET_Y_LPARAM(lparam);
                    self->push_event(event);
                    return 0;
                default:
                    return DefWindowProcW(hwnd, message, wparam, lparam);
            }
        }
#elif defined(__linux__)
        [[nodiscard]] xcb_atom_t intern_atom(const char* name, const uint16_t length) noexcept {
            const auto cookie = xcb_intern_atom(m_connection, 0, length, name);
            auto* reply = xcb_intern_atom_reply(m_connection, cookie, nullptr);
            if (!reply)
                return XCB_ATOM_NONE;
            const xcb_atom_t atom = reply->atom;
            std::free(reply);
            return atom;
        }

        void set_title_native(const char* title) noexcept {
            if (!m_connection || m_window == XCB_WINDOW_NONE || !title)
                return;
            const auto length = static_cast<uint32_t>(std::strlen(title));
            xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, length, title);
            if (m_net_wm_name != XCB_ATOM_NONE && m_utf8_string != XCB_ATOM_NONE) {
                xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                    m_net_wm_name, m_utf8_string, 8, length, title);
            }
            xcb_flush(m_connection);
        }
#endif

#pragma endregion

    public:

#pragma region Constructors

        Window() noexcept = default;

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        [[nodiscard]] bool create(const WindowConfiguration& config) noexcept {
            if (m_created)
                return false;
            m_width = config.width;
            m_height = config.height;
            m_framebuffer_width = config.width;
            m_framebuffer_height = config.height;
            m_resizable = config.resizable;
            m_decorated = config.decorated;
#if defined(_WIN32)
            m_instance = GetModuleHandleW(nullptr);
            if (!register_window_class(m_instance))
                return false;

            m_style = config.decorated ? (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX)
                                       : WS_POPUP;
            if (config.resizable)
                m_style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
            m_ex_style = config.always_on_top ? WS_EX_TOPMOST : 0;

            RECT rect{ .left = 0, .top = 0, .right = static_cast<LONG>(config.width), .bottom = static_cast<LONG>(config.height) };
            if (config.decorated && !AdjustWindowRectEx(&rect, m_style, FALSE, m_ex_style))
                return false;
            wchar_t* wide_title = utf8_to_wide(config.title);
            if (!wide_title)
                return false;
            const int x = config.x < 0 ? CW_USEDEFAULT : config.x;
            const int y = config.y < 0 ? CW_USEDEFAULT : config.y;
            m_window = CreateWindowExW(m_ex_style, WindowClassName, wide_title, m_style,
                x, y, rect.right - rect.left, rect.bottom - rect.top,
                nullptr, nullptr, m_instance, this);
            std::free(wide_title);
            if (!m_window)
                return false;
            m_created = true;
            if (config.maximized)
                ShowWindow(m_window, SW_SHOWMAXIMIZED);
            else if (config.visible)
                ShowWindow(m_window, SW_SHOWNORMAL);
            else
                ShowWindow(m_window, SW_HIDE);
            UpdateWindow(m_window);
            m_visible = config.visible;
            m_maximized = config.maximized;
            RECT client{};
            if (GetClientRect(m_window, &client)) {
                m_width = static_cast<uint32_t>(client.right - client.left);
                m_height = static_cast<uint32_t>(client.bottom - client.top);
                m_framebuffer_width = m_width;
                m_framebuffer_height = m_height;
            }
            return true;
#elif defined(__linux__)
            int screen_index = 0;
            m_connection = xcb_connect(nullptr, &screen_index);
            if (!m_connection || xcb_connection_has_error(m_connection)) {
                if (m_connection)
                    xcb_disconnect(m_connection);
                m_connection = nullptr;
                return false;
            }
            const xcb_setup_t* setup = xcb_get_setup(m_connection);
            auto iterator = xcb_setup_roots_iterator(setup);
            for (int i = 0; i < screen_index && iterator.rem; ++i)
                xcb_screen_next(&iterator);
            if (!iterator.rem || !iterator.data) {
                destroy();
                return false;
            }
            xcb_screen_t* screen = iterator.data;
            m_window = xcb_generate_id(m_connection);
            uint32_t value_mask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
            uint32_t values[2] = {
                screen->black_pixel,
                XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_FOCUS_CHANGE |
                XCB_EVENT_MASK_KEY_PRESS | XCB_EVENT_MASK_KEY_RELEASE |
                XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE |
                XCB_EVENT_MASK_POINTER_MOTION
            };
            uint16_t window_width = static_cast<uint16_t>(config.width > 65535 ? 65535 : config.width);
            uint16_t window_height = static_cast<uint16_t>(config.height > 65535 ? 65535 : config.height);
            xcb_create_window(m_connection, XCB_COPY_FROM_PARENT, m_window, screen->root,
                static_cast<int16_t>(config.x < 0 ? 0 : config.x),
                static_cast<int16_t>(config.y < 0 ? 0 : config.y),
                window_width, window_height, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
                screen->root_visual, value_mask, values);

            m_wm_protocols = intern_atom("WM_PROTOCOLS", 12);
            m_wm_delete_window = intern_atom("WM_DELETE_WINDOW", 16);
            m_net_wm_name = intern_atom("_NET_WM_NAME", 12);
            m_utf8_string = intern_atom("UTF8_STRING", 11);
            if (m_wm_protocols != XCB_ATOM_NONE && m_wm_delete_window != XCB_ATOM_NONE) {
                xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                    m_wm_protocols, XCB_ATOM_ATOM, 32, 1, &m_wm_delete_window);
            }
            set_title_native(config.title ? config.title : "");

            // EWMH window decoration/state hints are window-manager requests.
            if (!config.decorated) {
                const xcb_atom_t motif = intern_atom("_MOTIF_WM_HINTS", 15);
                if (motif != XCB_ATOM_NONE) {
                    const uint32_t hints[5] = { 2, 0, 0, 0, 0 };
                    xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                        motif, motif, 32, 5, hints);
                }
            }
            if (!config.resizable) {
                const xcb_atom_t normal_hints = intern_atom("WM_NORMAL_HINTS", 15);
                const xcb_atom_t size_hints = intern_atom("WM_SIZE_HINTS", 13);
                if (normal_hints != XCB_ATOM_NONE && size_hints != XCB_ATOM_NONE) {
                    // PMinSize | PMaxSize; fixed to the requested client dimensions.
                    const uint32_t hints[18] = {
                        (1u << 4) | (1u << 5), 0, 0, 0, 0,
                        config.width, config.height, config.width, config.height,
                        0, 0, 0, 0, 0, 0, 0, 0, 0
                    };
                    xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                        normal_hints, size_hints, 32, 18, hints);
                }
            }
            if (config.always_on_top) {
                const xcb_atom_t state = intern_atom("_NET_WM_STATE", 13);
                const xcb_atom_t above = intern_atom("_NET_WM_STATE_ABOVE", 19);
                if (state != XCB_ATOM_NONE && above != XCB_ATOM_NONE)
                    xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                        state, XCB_ATOM_ATOM, 32, 1, &above);
            }
            if (config.visible)
                xcb_map_window(m_connection, m_window);
            xcb_flush(m_connection);
            m_created = true;
            m_visible = config.visible;
            return xcb_connection_has_error(m_connection) == 0;
#endif
        }

#pragma endregion

#pragma region Destructors

        ~Window() noexcept { destroy(); }

        void destroy() noexcept {
            if (!m_created
#if defined(_WIN32)
                && !m_window
#elif defined(__linux__)
                && !m_connection
#endif
            )
                return;
#if defined(_WIN32)
            if (m_window) {
                DestroyWindow(m_window);
                m_window = nullptr;
            }
#elif defined(__linux__)
            if (m_connection) {
                if (m_window != XCB_WINDOW_NONE)
                    xcb_destroy_window(m_connection, m_window);
                xcb_flush(m_connection);
                xcb_disconnect(m_connection);
                m_connection = nullptr;
                m_window = XCB_WINDOW_NONE;
            }
#endif
            m_created = false;
            m_should_close = false;
            m_focused = false;
            m_visible = false;
            m_minimized = false;
            m_maximized = false;
            m_close_event_queued = false;
            m_event_read = m_event_write = m_event_count = 0;
        }

#pragma endregion

#pragma region Methods

#pragma region Checks

        [[nodiscard]] bool is_created() const noexcept { return m_created; }
        [[nodiscard]] bool is_decorated() const noexcept { return m_decorated; }
        [[nodiscard]] bool is_focused() const noexcept { return m_focused; }
        [[nodiscard]] bool is_fullscreen() const noexcept { return m_fullscreen; }
        [[nodiscard]] bool is_maximized() const noexcept { return m_maximized; }
        [[nodiscard]] bool is_minimized() const noexcept { return m_minimized; }
        [[nodiscard]] bool is_open() const noexcept { return m_created; }
        [[nodiscard]] bool is_resizable() const noexcept { return m_resizable; }
        [[nodiscard]] bool is_visible() const noexcept { return m_visible; }
        [[nodiscard]] bool should_close() const noexcept { return m_should_close; }

#pragma endregion

#pragma region Getters

        [[nodiscard]] uint64_t dropped_event_count() const noexcept { return m_dropped_events; }
        [[nodiscard]] uint32_t width() const noexcept { return m_width; }
        [[nodiscard]] uint32_t height() const noexcept { return m_height; }
        [[nodiscard]] uint32_t framebuffer_width() const noexcept { return m_framebuffer_width; }
        [[nodiscard]] uint32_t framebuffer_height() const noexcept { return m_framebuffer_height; }
        [[nodiscard]] std::size_t pending_event_count() const noexcept { return m_event_count; }
        [[nodiscard]] int32_t x() const noexcept { return m_x; }
        [[nodiscard]] int32_t y() const noexcept { return m_y; }
#if defined(_WIN32)
        [[nodiscard]] HINSTANCE native_instance() const noexcept { return m_instance; }
        [[nodiscard]] HWND native_window() const noexcept { return m_window; }
#elif defined(linux)
        [[nodiscard]] xcb_connection_t* native_connection() const noexcept { return m_connection; }
        [[nodiscard]] xcb_window_t native_window() const noexcept { return m_window; }
#endif

#pragma endregion

        void poll_events() noexcept {
            if (!m_created)
                return;
#if defined(_WIN32)
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) {
                    m_should_close = true;
                    if (!m_close_event_queued) {
                        WindowEvent event{};
                        event.type = WindowEventType::Close;
                        push_event(event);
                        m_close_event_queued = true;
                    }
                    continue;
                }

                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
#elif defined(__linux__)
            while (auto* event = xcb_poll_for_event(m_connection)) {
                const uint8_t type = event->response_type & 0x7f;
                WindowEvent out{};
                switch (type) {
                    case XCB_CLIENT_MESSAGE: {
                        const auto* message = reinterpret_cast<xcb_client_message_event_t*>(event);
                        if (message->type == m_wm_protocols && message->data.data32[0] == m_wm_delete_window) {
                            m_should_close = true;
                            if (!m_close_event_queued) {
                                out.type = WindowEventType::Close;
                                push_event(out);
                                m_close_event_queued = true;
                            }
                        }
                        break;
                    }
                    case XCB_CONFIGURE_NOTIFY: {
                        const auto* configure = reinterpret_cast<xcb_configure_notify_event_t*>(event);
                        m_x = configure->x;
                        m_y = configure->y;
                        if (m_width != configure->width || m_height != configure->height) {
                            m_width = configure->width;
                            m_height = configure->height;
                            m_framebuffer_width = m_width;
                            m_framebuffer_height = m_height;
                            out.type = WindowEventType::Resize;
                            out.width = m_width;
                            out.height = m_height;
                            push_event(out);
                        }
                        out = {};
                        out.type = WindowEventType::Move;
                        out.x = m_x;
                        out.y = m_y;
                        push_event(out);
                        break;
                    }
                    case XCB_FOCUS_IN:
                        m_focused = true;
                        out.type = WindowEventType::FocusGained;
                        push_event(out);
                        break;
                    case XCB_FOCUS_OUT:
                        m_focused = false;
                        out.type = WindowEventType::FocusLost;
                        push_event(out);
                        break;
                    case XCB_MAP_NOTIFY:
                        m_visible = true;
                        out.type = WindowEventType::Shown;
                        push_event(out);
                        break;
                    case XCB_UNMAP_NOTIFY:
                        m_visible = false;
                        out.type = WindowEventType::Hidden;
                        push_event(out);
                        break;
                    case XCB_KEY_PRESS: {
                        const auto* key = reinterpret_cast<xcb_key_press_event_t*>(event);
                        out.type = WindowEventType::KeyPressed;
                        out.key = key->detail;
                        out.modifiers = key->state;
                        push_event(out);
                        break;
                    }
                    case XCB_KEY_RELEASE: {
                        const auto* key = reinterpret_cast<xcb_key_release_event_t*>(event);
                        out.type = WindowEventType::KeyReleased;
                        out.key = key->detail;
                        out.modifiers = key->state;
                        push_event(out);
                        break;
                    }
                    case XCB_BUTTON_PRESS:
                    case XCB_BUTTON_RELEASE: {
                        const auto* button = reinterpret_cast<xcb_button_press_event_t*>(event);
                        if (button->detail == 4 || button->detail == 5 || button->detail == 6 || button->detail == 7) {
                            if (type == XCB_BUTTON_PRESS) {
                                out.type = WindowEventType::MouseScrolled;
                                out.data = button->detail == 4 ? 120 : button->detail == 5 ? -120
                                    : button->detail == 6 ? -120 : 120;
                                out.x = button->event_x;
                                out.y = button->event_y;
                                push_event(out);
                            }
                        } else {
                            out.type = type == XCB_BUTTON_PRESS
                                ? WindowEventType::MouseButtonPressed : WindowEventType::MouseButtonReleased;
                            out.data = button->detail;
                            out.x = button->event_x;
                            out.y = button->event_y;
                            out.modifiers = button->state;
                            push_event(out);
                        }
                        break;
                    }
                    case XCB_MOTION_NOTIFY: {
                        const auto* motion = reinterpret_cast<xcb_motion_notify_event_t*>(event);
                        out.type = WindowEventType::MouseMoved;
                        out.x = motion->event_x;
                        out.y = motion->event_y;
                        out.modifiers = motion->state;
                        push_event(out);
                        break;
                    }
                    default:
                        break;
                }
                std::free(event);
            }
#endif
        }

        [[nodiscard]] bool poll_event(WindowEvent& event) noexcept {
            if (m_event_count == 0)
                return false;
            event = m_events[m_event_read];
            m_event_read = (m_event_read + 1) % EventCapacity;
            --m_event_count;
            return true;
        }

        void focus() noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            SetForegroundWindow(m_window);
#else
            xcb_set_input_focus(m_connection, XCB_INPUT_FOCUS_POINTER_ROOT, m_window, XCB_CURRENT_TIME);
            xcb_flush(m_connection);
#endif
        }

        void hide() noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            ShowWindow(m_window, SW_HIDE);
#else
            xcb_unmap_window(m_connection, m_window); xcb_flush(m_connection);
#endif
            m_visible = false;
        }

        void maximize() noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            ShowWindow(m_window, SW_MAXIMIZE);
#else
            const auto state = intern_atom("_NET_WM_STATE", 13);
            const auto vertical = intern_atom("_NET_WM_STATE_MAXIMIZED_VERT", 28);
            const auto horizontal = intern_atom("_NET_WM_STATE_MAXIMIZED_HORZ", 28);
            if (state != XCB_ATOM_NONE && vertical != XCB_ATOM_NONE && horizontal != XCB_ATOM_NONE) {
                xcb_client_message_event_t event{};
                event.response_type = XCB_CLIENT_MESSAGE;
                event.window = m_window;
                event.type = state;
                event.format = 32;
                event.data.data32[0] = 1;
                event.data.data32[1] = vertical;
                event.data.data32[2] = horizontal;
                event.data.data32[3] = 1;
                xcb_send_event(m_connection, 0, xcb_setup_roots_iterator(xcb_get_setup(m_connection)).data->root,
                    XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                    reinterpret_cast<const char*>(&event));
                xcb_flush(m_connection);
            }
#endif
        }

        void minimize() noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            ShowWindow(m_window, SW_MINIMIZE);
#else
            const auto change_state = intern_atom("WM_CHANGE_STATE", 15);
            if (change_state != XCB_ATOM_NONE) {
                xcb_client_message_event_t event{};
                event.response_type = XCB_CLIENT_MESSAGE;
                event.window = m_window;
                event.type = change_state;
                event.format = 32;
                event.data.data32[0] = 3; // IconicState (ICCCM)
                auto* setup = xcb_get_setup(m_connection);
                xcb_send_event(m_connection, 0, xcb_setup_roots_iterator(setup).data->root,
                    XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                    reinterpret_cast<const char*>(&event));
                xcb_flush(m_connection);
            }
#endif
        }

        void request_close() noexcept {
            if (m_should_close)
                return;
            m_should_close = true;
            if (!m_close_event_queued) {
                WindowEvent event{};
                event.type = WindowEventType::Close;
                push_event(event);
                m_close_event_queued = true;
            }
        }

        void restore() noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            ShowWindow(m_window, SW_RESTORE);
#else
            const auto state = intern_atom("_NET_WM_STATE", 13);
            const auto vertical = intern_atom("_NET_WM_STATE_MAXIMIZED_VERT", 28);
            const auto horizontal = intern_atom("_NET_WM_STATE_MAXIMIZED_HORZ", 28);
            if (state != XCB_ATOM_NONE && vertical != XCB_ATOM_NONE && horizontal != XCB_ATOM_NONE) {
                xcb_client_message_event_t event{};
                event.response_type = XCB_CLIENT_MESSAGE; event.window = m_window; event.type = state; event.format = 32;
                event.data.data32[0] = 0; event.data.data32[1] = vertical; event.data.data32[2] = horizontal; event.data.data32[3] = 1;
                auto* setup = xcb_get_setup(m_connection);
                auto root = xcb_setup_roots_iterator(setup).data->root;
                xcb_send_event(m_connection, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                    reinterpret_cast<const char*>(&event));
                xcb_flush(m_connection);
            }
#endif
        }

        void show() noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            ShowWindow(m_window, SW_SHOW);
#else
            xcb_map_window(m_connection, m_window); xcb_flush(m_connection);
#endif
            m_visible = true;
        }

        void set_always_on_top(const bool enabled) noexcept {
#if defined(_WIN32)
            if (m_window)
                SetWindowPos(m_window, enabled ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#else
            if (m_created) {
                const auto state = intern_atom("_NET_WM_STATE", 13);
                const auto above = intern_atom("_NET_WM_STATE_ABOVE", 19);
                if (state != XCB_ATOM_NONE && above != XCB_ATOM_NONE) {
                    xcb_client_message_event_t event{};
                    event.response_type = XCB_CLIENT_MESSAGE; event.window = m_window; event.type = state; event.format = 32;
                    event.data.data32[0] = enabled ? 1 : 0; event.data.data32[1] = above; event.data.data32[3] = 1;
                    auto* setup = xcb_get_setup(m_connection);
                    xcb_send_event(m_connection, 0, xcb_setup_roots_iterator(setup).data->root,
                        XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                        reinterpret_cast<const char*>(&event));
                    xcb_flush(m_connection);
                }
            }
#endif
        }

        void set_borderless(const bool enabled) noexcept { set_decorated(!enabled); }

        void set_decorated(const bool enabled) noexcept {
            m_decorated = enabled;
#if defined(_WIN32)
            if (m_window) {
                LONG_PTR style = GetWindowLongPtrW(m_window, GWL_STYLE);
                if (enabled) style |= WS_OVERLAPPEDWINDOW;
                else style &= ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW);
                SetWindowLongPtrW(m_window, GWL_STYLE, style);
                SetWindowPos(m_window, nullptr, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }
#else
            if (m_created) {
                const auto motif = intern_atom("_MOTIF_WM_HINTS", 15);
                if (motif != XCB_ATOM_NONE) {
                    const uint32_t hints[5] = { 2, 0, enabled ? 1u : 0u, 0, 0 };
                    xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window, motif, motif, 32, 5, hints);
                    xcb_flush(m_connection);
                }
            }
#endif
        }

        void set_fullscreen(const bool enabled) noexcept {
            if (!m_created || enabled == m_fullscreen) return;
#if defined(_WIN32)
            if (enabled) {
                m_windowed_style = static_cast<DWORD>(GetWindowLongPtrW(m_window, GWL_STYLE));
                m_windowed_ex_style = static_cast<DWORD>(GetWindowLongPtrW(m_window, GWL_EXSTYLE));
                GetWindowRect(m_window, &m_windowed_rect);
                MONITORINFO monitor{};
                monitor.cbSize = sizeof(monitor);
                HMONITOR handle = MonitorFromWindow(m_window, MONITOR_DEFAULTTONEAREST);
                if (!GetMonitorInfoW(handle, &monitor)) return;
                SetWindowLongPtrW(m_window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
                SetWindowPos(m_window, HWND_TOP,
                    monitor.rcMonitor.left, monitor.rcMonitor.top,
                    monitor.rcMonitor.right - monitor.rcMonitor.left,
                    monitor.rcMonitor.bottom - monitor.rcMonitor.top,
                    SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
            } else {
                SetWindowLongPtrW(m_window, GWL_STYLE, m_windowed_style);
                SetWindowLongPtrW(m_window, GWL_EXSTYLE, m_windowed_ex_style);
                SetWindowPos(m_window, nullptr,
                    m_windowed_rect.left, m_windowed_rect.top,
                    m_windowed_rect.right - m_windowed_rect.left,
                    m_windowed_rect.bottom - m_windowed_rect.top,
                    SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOOWNERZORDER);
            }
#else
            const auto state = intern_atom("_NET_WM_STATE", 13);
            const auto fullscreen = intern_atom("_NET_WM_STATE_FULLSCREEN", 24);
            if (state != XCB_ATOM_NONE && fullscreen != XCB_ATOM_NONE) {
                xcb_client_message_event_t event{};
                event.response_type = XCB_CLIENT_MESSAGE;
                event.window = m_window;
                event.type = state;
                event.format = 32;
                event.data.data32[0] = enabled ? 1 : 0; // add / remove
                event.data.data32[1] = fullscreen;
                event.data.data32[3] = 1; // normal application source
                auto* setup = xcb_get_setup(m_connection);
                xcb_send_event(m_connection, 0, xcb_setup_roots_iterator(setup).data->root,
                    XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                    reinterpret_cast<const char*>(&event));
                xcb_flush(m_connection);
            }
#endif
            m_fullscreen = enabled;
        }

        void set_opacity(const float opacity) noexcept {
            if (!m_created)
                return;
            const float clamped = opacity < 0.0f ? 0.0f : opacity > 1.0f ? 1.0f : opacity;
#if defined(_WIN32)
            LONG_PTR ex_style = GetWindowLongPtrW(m_window, GWL_EXSTYLE);
            if (clamped < 1.0f) {
                ex_style |= WS_EX_LAYERED;
                SetWindowLongPtrW(m_window, GWL_EXSTYLE, ex_style);
                SetLayeredWindowAttributes(m_window, 0,
                    static_cast<BYTE>(clamped * 255.0f + 0.5f), LWA_ALPHA);
            } else {
                ex_style &= ~static_cast<LONG_PTR>(WS_EX_LAYERED);
                SetWindowLongPtrW(m_window, GWL_EXSTYLE, ex_style);
            }
#else
            const auto opacity_atom = intern_atom("_NET_WM_WINDOW_OPACITY", 21);
            if (opacity_atom != XCB_ATOM_NONE) {
                const uint32_t value = static_cast<uint32_t>(clamped * 4294967295.0f + 0.5f);
                xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, m_window,
                    opacity_atom, XCB_ATOM_CARDINAL, 32, 1, &value);
                xcb_flush(m_connection);
            }
#endif
        }

        void set_position(const int32_t x, const int32_t y) noexcept {
            if (!m_created) return;
#if defined(_WIN32)
            SetWindowPos(m_window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#else
            const int32_t values[2] = { x, y };
            xcb_configure_window(m_connection, m_window, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y, values);
            xcb_flush(m_connection);
#endif
        }

        void set_resizable(const bool enabled) noexcept {
            m_resizable = enabled;
#if defined(_WIN32)
            if (m_window) {
                LONG_PTR style = GetWindowLongPtrW(m_window, GWL_STYLE);
                if (enabled) style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
                else style &= ~(static_cast<LONG_PTR>(WS_THICKFRAME | WS_MAXIMIZEBOX));
                SetWindowLongPtrW(m_window, GWL_STYLE, style);
                SetWindowPos(m_window, nullptr, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }
#endif
            // XCB: fixed-size WM_NORMAL_HINTS are applied at creation; changing this at runtime
            // requires updating WM_NORMAL_HINTS with the current dimensions.
        }

        void set_size(const uint32_t width, const uint32_t height) noexcept {
            if (!m_created || width == 0 || height == 0) return;
#if defined(_WIN32)
            RECT rect{ .left = 0, .top = 0, .right = static_cast<LONG>(width), .bottom = static_cast<LONG>(height) };
            AdjustWindowRectEx(&rect, static_cast<DWORD>(GetWindowLongPtrW(m_window, GWL_STYLE)), FALSE,
                static_cast<DWORD>(GetWindowLongPtrW(m_window, GWL_EXSTYLE)));
            SetWindowPos(m_window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
#else
            const uint32_t values[2] = { width, height };
            xcb_configure_window(m_connection, m_window, XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, values);
            xcb_flush(m_connection);
#endif
        }

        void set_title(const char* title) noexcept {
            if (!m_created || !title) return;
#if defined(_WIN32)
            if (wchar_t* wide = utf8_to_wide(title)) { SetWindowTextW(m_window, wide); std::free(wide); }
#else
            set_title_native(title);
#endif
        }

#pragma endregion

    };

}