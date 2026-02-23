#pragma once
#include "utils.h"
#include "../mmap_vector.h"
#include <map>

namespace io_utils {
    template <impl::is_ordered_message T> requires std::is_trivially_copyable_v<T>
    class disk_cache {
        mmaped_vector<T> cache;
        std::map<T, std::size_t> offset_mapping;

        class disk_cache_iterator {
        public:
            using map_type = std::map<T, std::size_t>;
            using map_iterator = map_type::const_iterator;

            using iterator_category = std::forward_iterator_tag;
            using value_type        = T;
            using difference_type   = std::ptrdiff_t;
            using pointer           = const T*;
            using reference         = const T&;

            disk_cache_iterator(map_iterator map_it, const std::span<T> vec) : map_it_(map_it), vec_(vec) {}

            reference operator*() const {
                return vec_.at(map_it_->second);
            }

            pointer operator->() const {
                return &(**this);
            }

            disk_cache_iterator& operator++() {
                ++map_it_;
                return *this;
            }

            disk_cache_iterator operator++(int) {
                disk_cache_iterator tmp = *this;
                ++(*this);
                return tmp;
            }

            bool operator==(const disk_cache_iterator& other) const {
                return map_it_ == other.map_it_;
            }

            bool operator!=(const disk_cache_iterator& other) const {
                return !(*this == other);
            }

        private:
            map_iterator map_it_;
            const std::span<T> vec_;
        };
    public:
        explicit disk_cache(const std::filesystem::path& filename) : cache(filename) {
            for (std::size_t i = 0; i < cache.size(); ++i)
                offset_mapping[get_key(cache[i])] = i;
        }

        bool contains(const T& val) const noexcept {
            return offset_mapping.contains(get_key(val));
        }

        std::optional<T> get(const T& val) noexcept {
            auto ret = offset_mapping.find(get_key(val));
            if (ret == offset_mapping.end())
                return std::nullopt;
            return ret->second;
        }

        void remove(const T& val) noexcept {
            const auto& current_key = get_key(val);
            auto it = offset_mapping.find(current_key);
            if (it == offset_mapping.end())
                return;
            const auto& current_index = it->second;

            // This particular order makes sure that every corner case is covered.
            offset_mapping[get_key(cache.back())] = current_index;
            offset_mapping.erase(current_key);

            std::swap(cache.at(current_index), cache.back());
            cache.pop_back();
        }

        void clear() noexcept {
            offset_mapping.clear();
            cache.clear();
        }

        template <bool force=false>
        void insert(const T& val) {
            const auto& key = get_key(val);
            auto it = offset_mapping.find(key);

            if (it == offset_mapping.end()) {
                cache.push_back(val);
                offset_mapping[key] = cache.size() - 1;
                return;
            }

            if constexpr (force) {
                cache[it->second] = val;
            }
        }

        [[nodiscard]] bool empty() const noexcept {
            return offset_mapping.empty();
        }

        [[nodiscard]] std::size_t size() const noexcept {
            return cache.size();
        }

        auto begin(this auto& self) noexcept {
            return disk_cache_iterator(self.offset_mapping.begin(), self.cache);
        }

        auto end(this auto& self) noexcept {
            return disk_cache_iterator(self.offset_mapping.end(), self.cache);
        }
    };
}
