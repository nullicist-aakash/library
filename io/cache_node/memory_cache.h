#pragma once
#include "utils.h"
#include "../sql/impl.h"
#include <set>

namespace io_utils {
    template <typename T> requires (impl::is_ordered_message<T> || impl::is_db_table_node<T>)
    class memory_cache {
        std::set<
            T,
            std::conditional_t<
                impl::is_ordered_message<T>,
                std::less<T>,
                impl::db_node_comparator<T>
            >
        > cache;

    public:
        constexpr bool contains(const T& val) const noexcept {
            return cache.contains(val);
        }

        std::optional<T> get(const T& val) noexcept {
            auto ret = cache.find(val);
            if (ret == cache.end())
                return std::nullopt;
            return *ret;
        }

        constexpr void remove(const T& val) noexcept {
            cache.erase(val);
        }

        constexpr void clear() noexcept {
            cache.clear();
        }

        template <bool force=false>
        constexpr void insert(const T& val) noexcept {
            auto it = cache.find(val);
            if (force) {
                // The set equality is based upon <=> and that may represent a subset of actual value
                if (it != cache.end()) {
                    cache.erase(it);
                    cache.insert(val);
                }
                return;
            }
            if (it == cache.end())
                cache.insert(val);
        }

        [[nodiscard]] constexpr bool empty() const noexcept {
            return cache.empty();
        }

        [[nodiscard]] constexpr std::size_t size() const noexcept {
            return cache.size();
        }

        auto begin(this auto& self) {
            return self.cache.begin();
        }

        auto end(this auto& self) {
            return self.cache.end();
        }
    };
}
