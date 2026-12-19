#pragma once

#pragma region Dependencies

#include "NetworkError.hpp"
#include "SocketHandle.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#pragma endregion

namespace Networking {
#pragma region Binary Stream Helpers

    class ByteWriter {
    protected:

#pragma region Properties

        std::span<std::byte> buffer;
        std::size_t cursor = 0;

#pragma endregion

    public:
        explicit constexpr ByteWriter(const std::span<std::byte> buf) noexcept : buffer(buf) {
        }

        [[nodiscard]] constexpr std::size_t offset() const noexcept { return cursor; }
        [[nodiscard]] constexpr std::size_t capacity() const noexcept { return buffer.size(); }
        [[nodiscard]] constexpr std::size_t remaining() const noexcept { return buffer.size() - cursor; }
        [[nodiscard]] constexpr std::span<const std::byte> written() const noexcept { return buffer.first(cursor); }

        constexpr void reset() noexcept { cursor = 0; }

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] bool write(const T &value) noexcept {
            if (remaining() < sizeof(T))
                return false;

            std::memcpy(buffer.data() + cursor, &value, sizeof(T));
            cursor += sizeof(T);
            return true;
        }

        [[nodiscard]] bool write_bytes(std::span<const std::byte> data) noexcept {
            if (remaining() < data.size())
                return false;

            if (!data.empty()) {
                std::memcpy(buffer.data() + cursor, data.data(), data.size());
                cursor += data.size();
            }
            return true;
        }

        // Patch an earlier offset (useful for writing payload lengths or headers)
        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] bool write_at(std::size_t pos, const T &value) noexcept {
            if (pos + sizeof(T) > buffer.size())
                return false;

            std::memcpy(buffer.data() + pos, &value, sizeof(T));
            return true;
        }
    };

    class ByteReader {
    protected:

#pragma region Properties

        std::span<const std::byte> buffer;
        std::size_t cursor = 0;

#pragma endregion

    public:
        explicit constexpr ByteReader(const std::span<const std::byte> buf) noexcept : buffer(buf) {
        }

        [[nodiscard]] constexpr std::size_t offset() const noexcept { return cursor; }
        [[nodiscard]] constexpr std::size_t size() const noexcept { return buffer.size(); }
        [[nodiscard]] constexpr std::size_t remaining() const noexcept { return buffer.size() - cursor; }
        [[nodiscard]] constexpr bool empty() const noexcept { return cursor >= buffer.size(); }

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] bool read(T &out) noexcept {
            if (remaining() < sizeof(T))
                return false;

            std::copy_n(buffer.data() + cursor, sizeof(T), &out);
            cursor += sizeof(T);
            return true;
        }

        [[nodiscard]] bool read_bytes(std::span<std::byte> out) noexcept {
            if (remaining() < out.size())
                return false;

            if (!out.empty()) {
                std::copy_n(buffer.data() + cursor, out.size(), out.data());
                cursor += out.size();
            }
            return true;
        }
    };

#pragma endregion

#pragma region Data Transfer Types & Registry

    using NetworkId = std::uint16_t;
    using TypeId = std::uint8_t;
    using MethodId = std::uint8_t;

    inline constexpr NetworkId InvalidNetworkId = std::numeric_limits<NetworkId>::max();
    inline constexpr TypeId InvalidTypeId = std::numeric_limits<TypeId>::max();

    struct ClassDescriptor {
        // Unpacks constructor payload from reader, instantiates the object, and returns its pointer.
        // Must set `out_ok = false` if deserialization fails or packet is malformed.
        using ConstructFn = void* (*)(ByteReader &reader, void *user_context, bool &out_ok);

        // Unpacks method payload for `method_id` and invokes it on `instance`.
        using InvokeFn = bool (*)(void *instance, MethodId method_id, ByteReader &reader, void *user_context);

        // Optional destructor callback when an object is destroyed remotely or pool is cleared.
        using DestroyFn = void (*)(void *instance, void *user_context);

        ConstructFn construct = nullptr;
        InvokeFn invoke = nullptr;
        DestroyFn destroy = nullptr;
    };

    class DTCRegistry {
    protected:
        static constexpr std::size_t MaxClasses = 255; // 255 reserved for InvalidTypeId
        ClassDescriptor descriptors[MaxClasses]{};
        TypeId count = 0;

    public:
        constexpr DTCRegistry() noexcept = default;

        [[nodiscard]] constexpr TypeId register_class(ClassDescriptor desc) noexcept {
            if (count >= MaxClasses)
                return InvalidTypeId;

            const TypeId id = count++;
            descriptors[id] = desc;
            return id;
        }

        [[nodiscard]] constexpr const ClassDescriptor *get(TypeId id) const noexcept {
            if (id >= count)
                return nullptr;
            return &descriptors[id];
        }
    };

#pragma endregion

#pragma region Object Pool

    class DTOPool {
    public:
        struct Entry {
            void *instance = nullptr;
            TypeId type_id = InvalidTypeId;
            bool active = false;
        };

    protected:
        static constexpr std::size_t MaxObjects = 0xFFFF; // 0xFFFF reserved for InvalidNetworkId

        std::vector<Entry> entries;
        std::vector<NetworkId> free_list;
        std::unordered_map<const void *, NetworkId> reverse_lookup;

    public:
        DTOPool() {
            entries.reserve(256);
            free_list.reserve(64);
        }

        // Allocates the next available NetworkId (mirrors Luau's initialize)
        [[nodiscard]] NetworkId allocate(void *instance, TypeId type_id, ErrorInfo &error) {
            if (!instance || type_id == InvalidTypeId) {
                error = {Error::InvalidArgument, 0};
                return InvalidNetworkId;
            }

            if (reverse_lookup.contains(instance)) {
                error = {Error::InvalidState, 0};
                return InvalidNetworkId;
            }

            NetworkId id = InvalidNetworkId;

            if (!free_list.empty()) {
                id = free_list.back();
                free_list.pop_back();
                entries[id] = Entry{instance, type_id, true};
            } else {
                if (entries.size() >= MaxObjects) {
                    error = {Error::ResourceExhausted, 0};
                    return InvalidNetworkId;
                }
                id = static_cast<NetworkId>(entries.size());
                entries.push_back(Entry{instance, type_id, true});
            }

            reverse_lookup.emplace(instance, id);
            error.clear();
            return id;
        }

        // Binds a specific NetworkId received from the remote peer (mirrors Luau's handle -> construct)
        [[nodiscard]] bool bind(NetworkId id, void *instance, TypeId type_id, ErrorInfo &error) {
            if (id == InvalidNetworkId || !instance || type_id == InvalidTypeId) {
                error = {Error::InvalidArgument, 0};
                return false;
            }

            if (id >= entries.size()) {
                const std::size_t old_size = entries.size();
                entries.resize(static_cast<std::size_t>(id) + 1);

                // Any skipped IDs between old_size and id become available in the free list
                for (std::size_t skipped = old_size; skipped < id; ++skipped) {
                    free_list.push_back(static_cast<NetworkId>(skipped));
                }
            } else if (entries[id].active) {
                error = {Error::AddressInUse, 0};
                return false;
            } else {
                // Remove `id` from free_list if it was previously freed
                std::erase(free_list, id);
            }

            entries[id] = Entry{instance, type_id, true};
            reverse_lookup[instance] = id;
            error.clear();
            return true;
        }

        // Stops tracking an object (mirrors Luau's deinitialize)
        bool release(const void *instance) noexcept {
            auto it = reverse_lookup.find(instance);
            if (it == reverse_lookup.end())
                return false;

            const NetworkId id = it->second;
            reverse_lookup.erase(it);

            if (id < entries.size() && entries[id].active) {
                entries[id] = Entry{};
                free_list.push_back(id);
            }
            return true;
        }

        [[nodiscard]] NetworkId find_id(const void *instance) const noexcept {
            auto it = reverse_lookup.find(instance);
            return (it != reverse_lookup.end()) ? it->second : InvalidNetworkId;
        }

        [[nodiscard]] const Entry *find_entry(NetworkId id) const noexcept {
            if (id >= entries.size() || !entries[id].active)
                return nullptr;
            return &entries[id];
        }
    };

#pragma endregion

#pragma region Replicator

    class Replicator {
    protected:
        std::vector<std::byte> storage;
        ByteWriter writer;

        const DTCRegistry *registry = nullptr;
        DTOPool *pool = nullptr;
        void *user_context = nullptr;

        bool is_handling = false;
        std::vector<std::vector<std::byte> > deferred_packets;

    public:
        Replicator(std::size_t max_packet_size, const DTCRegistry &dtc_registry, DTOPool &dto_pool,
                   void *context = nullptr)
            : storage(max_packet_size)
              , writer(storage)
              , registry(&dtc_registry)
              , pool(&dto_pool)
              , user_context(context) {
        }

        // Resize packet buffer while preserving queued bytes (mirrors Luau's allocate)
        void allocate(std::size_t new_size) {
            if (storage.size() == new_size)
                return;

            const std::size_t current_offset = writer.offset();
            storage.resize(new_size);

            // Rebind span to new storage and restore cursor (clamped to new size)
            std::span<std::byte> old_written = std::span(storage).first(std::min(current_offset, new_size));
            writer = ByteWriter(storage);
            (void) writer.write_bytes(old_written);
        }

        [[nodiscard]] std::size_t pending_bytes() const noexcept {
            return writer.offset();
        }

        // Pack a construct instruction: [uint16_t id][uint8_t type_id][payload...]
        template<typename PackFn>
        [[nodiscard]] bool construct(const void *object, PackFn &&pack_payload, ErrorInfo &error) {
            const NetworkId id = pool->find_id(object);
            if (id == InvalidNetworkId) {
                error = {Error::InvalidState, 0};
                return false;
            }

            const auto *entry = pool->find_entry(id);
            if (!entry) {
                error = {Error::InvalidState, 0};
                return false;
            }

            // Rollback point in case payload overflows remaining packet buffer
            const std::size_t checkpoint = writer.offset();

            if (!writer.write(id) || !writer.write(entry->type_id)) {
                //restore_offset(checkpoint); TODO
                error = {Error::MessageTooLarge, 0};
                return false;
            }

            if (!std::forward<PackFn>(pack_payload)(writer)) {
                //restore_offset(checkpoint); TODO
                error = {Error::MessageTooLarge, 0};
                return false;
            }

            error.clear();
            return true;
        }

        // Pack a method invocation: [uint16_t id][uint8_t method_id][payload...]
        template
        [[nodiscard]] bool invoke(const void *object, MethodId method_id, PackFn &&pack_payload, ErrorInfo &error) {
            const NetworkId id = pool->find_id(object);
            if (id == InvalidNetworkId) {
                error = {Error::InvalidState, 0};
                return false;
            }
            const std::size_t checkpoint = writer.offset();
            if (!writer.write(id) || !writer.write(method_id)) {
                restore_offset(checkpoint);
                error = {Error::MessageTooLarge, 0};
                return false;
            }
            if (!std::forward(pack_payload)(writer)) {
                restore_offset(checkpoint);
                error = {Error::MessageTooLarge, 0};
                return false;
            }
            error.clear();
            return true;
        }

        // Re-entrant safe packet ingestion (mirrors Luau's receive + handle)
        [[nodiscard]] bool receive(std::span packet, ErrorInfo &error) {
            if (is_handling) {
                deferred_packets.emplace_back(packet.begin(), packet.end());
                error.clear();
                return true;
            }
            is_handling = true;
            bool ok = handle(packet, error);
            // Drain any packets queued recursively while handling
            std::size_t index = 0;
            while (ok && index < deferred_packets.size()) {
                ok = handle(deferred_packets[index], error);
                ++index;
            }
            deferred_packets.clear();
            is_handling = false;
            return ok;
        }

        // Flushes accumulated buffer through a user-supplied send callable: bool(std::span, ErrorInfo&)
        template
        [[nodiscard]] bool flush(SendFn &&send_fn, ErrorInfo &error) {
            const std::span payload = writer.written();
            if (payload.empty()) {
                error.clear();
                return true;
            }
            if (!std::forward(send_fn)(payload, error)) {
                return false;
            }
            std::memset(storage.data(), 0, payload.size());
            writer.reset();
            error.clear();
            return true;
        }

    protected:
        void restore_offset(std::size_t target_offset) noexcept {
            std::spanstd::byte valid_prefix = std::span(storage).first(target_offset);
            writer = ByteWriter(storage);
            (void) writer.write_bytes(valid_prefix);
        }

        [[nodiscard]] bool handle(std::span packet, ErrorInfo &error) {
            ByteReader reader(packet);
            while (!reader.empty()) {
                NetworkId id = InvalidNetworkId;
                if (!reader.read(id)) {
                    error = {Error::InvalidArgument, 0};
                    return false;
                }
                const auto *entry = pool->find_entry(id);
                if (entry != nullptr) {
                    // Object exists -> Next byte is MethodId
                    MethodId method_id = 0;
                    if (!reader.read(method_id)) {
                        error = {Error::InvalidArgument, 0};
                        return false;
                    }
                    const ClassDescriptor *desc = registry->get(entry->type_id);
                    if (!desc || !desc->invoke) {
                        error = {Error::InvalidState, 0};
                        return false;
                    }
                    if (!desc->invoke(entry->instance, method_id, reader, user_context)) {
                        error = {Error::InvalidArgument, 0};
                        return false;
                    }
                } else {
                    // Object does not exist -> Next byte is TypeId
                    TypeId type_id = InvalidTypeId;
                    if (!reader.read(type_id)) {
                        error = {Error::InvalidArgument, 0};
                        return false;
                    }
                    const ClassDescriptor *desc = registry->get(type_id);
                    if (!desc || !desc->construct) {
                        error = {Error::InvalidState, 0};
                        return false;
                    }
                    bool ok = false;
                    void *instance = desc->construct(reader, user_context, ok);
                    if (!ok || !instance) {
                        error = {Error::InvalidArgument, 0};
                        return false;
                    }
                    if (!pool->bind(id, instance, type_id, error)) {
                        if (desc->destroy) {
                            desc->destroy(instance, user_context);
                        }
                        return false;
                    }
                }
            }
            error.clear();
            return true;
        }
    };
#pragma endregion
}
