#pragma once

namespace io_utils {
    template <typename T>
    class identity_cache {
        /**
         * Checks if the cache contains the supplied value (only key portion is checked)
         * @return True if container contains the value.
         */
        constexpr bool contains(const T&) const noexcept {
            return false;
        }

        /**
         * Return the value stored for the corresponding key in the container.
         * @return nullopt if the key was not found.
         */
        std::optional<T> get(const T& val) noexcept {
            return val;
        }

        /**
         * Removes the element with the specified key from the cache. no-op if key not present.
         */
        constexpr void remove(const T&) noexcept {

        }

        /**
         * Clears the cache contents.
         */
        constexpr void clear() noexcept {

        }

        /**
         * Inserts the value into the cache.
         * @tparam force If true, we push (and replace) iff value doesn't match for corresponding key.
         *               If false, we push iff key doesn't already exist.
         */
        template <bool force=false>
        constexpr void insert(const T&) noexcept {

        }

        /**
         * Checks if the cache is empty.
         * @return True iff cache is empty.
         */
        constexpr bool empty() const noexcept {
            return true;
        }

        /**
         * Returns the number of elements in the cache.
         * @return Cache size.
         */
        [[nodiscard]] constexpr std::size_t size() const noexcept {
            return 0;
        }

        auto begin(this auto&) {
            return nullptr;
        }

        auto end(this auto&) {
            return nullptr;
        }
    };
}
