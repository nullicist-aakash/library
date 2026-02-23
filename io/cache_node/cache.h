#pragma once
#include "identity.h"
#include "memory_cache.h"
#include "disk_cache.h"
#include "sql_cache.h"

namespace io_utils::impl {
    template <typename T> concept is_cache = [] {
        template for (constexpr auto info: {^^identity_cache, ^^memory_cache, ^^disk_cache, ^^sqlite_cache})
            if constexpr (std::meta::template_of(^^T) == info)
                return true;
        return false;
    }();
}

namespace io_utils {
    template <typename T, template <typename> typename... cache_type> requires (impl::is_cache<cache_type<T>> && ... && true)
    class cache {
        std::tuple<cache_type<T>...> _cache;
        static constexpr auto N_elems = sizeof...(cache_type);
        static_assert(N_elems >= 1);
    public:
        /**
         * Constructor. The values from upper caches will be forcefully inserted (force=true) in the
         * lower caches to ensure things are consistent.
         * @param cache_ Sequence of caches where the first cache have higher precedence order.
         */
        explicit constexpr cache(cache_type<T>&&... cache_) : _cache(std::move(cache_)...) {
            memory_cache<T> seen_items;
            template for (auto& cash: _cache) {
                for (auto& seen: seen_items)
                    cash.template insert<true>(seen);

                for (auto& x: cash)
                    seen_items.insert(x);
            }
        }

        template <int I>
        auto& get_cache() {
            return std::get<I>(_cache);
        }

        /**
         * Return the value stored for the corresponding key in the cache.
         * Among multiple caches, the key in first cache will be returned.
         * @return nullopt if the key was not found.
         */
        std::optional<T> get(const T& val) noexcept {
            template for (const auto& cash: _cache) {
                auto res = cash.get(val);
                if (res)
                    return res;
            }
            return std::nullopt;
        }

        constexpr bool contains(const T& val) {
            if (![&] {
                template for (const auto& elem: _cache)
                    if (elem.contains(val))
                        return true;
                return false;
            }()) return false;

            template for (auto& elem: _cache)
                if (!elem.contains(val))
                    elem.insert(val);
                else
                    break;

            return true;
        }

        constexpr void remove(const T& val) noexcept {
            template for (const auto& elem: _cache)
                elem.remove(val);
        }

        constexpr void clear() noexcept {
            template for (const auto& elem: _cache)
                elem.clear();
        }

        template <bool force=false>
        constexpr void insert(const T& val) noexcept {
            template for (auto& elem: _cache)
                elem.template insert<force>(val);
        }

        [[nodiscard]] constexpr bool empty() const noexcept {
            template for (constexpr auto& elem: _cache)
                if (!elem.empty())
                    return false;

            return true;
        }

        constexpr auto begin() noexcept {
            return std::get<0>(_cache).begin();
        }

        constexpr auto end() noexcept {
            return std::get<0>(_cache).end();
        }

        // Returns a tuple of underlying caches
        constexpr auto& get(this auto& self) noexcept  {
            return self._cache;
        }
    };
}
