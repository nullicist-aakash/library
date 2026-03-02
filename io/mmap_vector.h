#pragma once
#include <filesystem>
#include <sys/mman.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdexcept>
#include <utility>
#include <system_error>
#include <cerrno>
#include <type_traits>
#include <cstring>
#include <numeric>
#include <fmt/format.h>
#include <spdlog/spdlog.h>

namespace io_utils::impl {
    template<std::size_t N>
    struct padding {
        std::byte data[N];
    };

    template<> struct padding<0> {};  // empty specialization

    template <typename T>
    concept mmap_vector_type = std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T>;

    const static std::size_t page_size = static_cast<std::size_t>(sysconf(_SC_PAGE_SIZE));

    template <mmap_vector_type T>
    struct alignas(std::max(sizeof(T), sizeof(std::size_t))) header {
    private:
        static constexpr std::size_t rem = sizeof(std::size_t) % sizeof(T);
        static constexpr std::size_t pad = rem == 0 ? 0 : sizeof(T) - rem;
    public:
        std::size_t n_items;    // Includes self's space
        [[no_unique_address]] padding<pad> p;
    };

    static_assert(sizeof(header<std::size_t>) == sizeof(std::size_t));
    static_assert(sizeof(header<std::uint32_t>) == sizeof(std::size_t));
    static_assert(sizeof(header<std::pair<const std::uint32_t, std::uint32_t>>) == sizeof(std::size_t));
    static_assert(sizeof(header<std::pair<const std::uint64_t, std::uint32_t>>) == 2 * sizeof(std::size_t));
}

namespace io_utils {
    template <impl::mmap_vector_type T>
    struct mmaped_vector {
        using header = impl::header<T>;

        static_assert(sizeof(header) % sizeof(T) == 0);
        static_assert(impl::mmap_vector_type<header>);

        explicit mmaped_vector(const std::filesystem::path& path)
        {
            SPDLOG_INFO("Opening the mmap vector on {} for type {}.", path.c_str(), std::meta::identifier_of(^^T));
            SPDLOG_DEBUG("Header size: {} bytes.", sizeof(header));
            SPDLOG_DEBUG("{} size: {} bytes.", std::meta::identifier_of(^^T), sizeof(T));

            const auto my_page_size_bytes = get_my_page_size_bytes();
            SPDLOG_DEBUG("Page size considered for our usage: {} bytes.", my_page_size_bytes);

            fd = [&] {
                const auto _fd = ::open(path.c_str(), O_RDWR | O_CREAT, 0644);
                if (_fd < 0)
                    throw std::system_error(errno, std::generic_category(), "open");
                return _fd;
            }();
            SPDLOG_DEBUG("Opened the fd: {}.", fd);

            const std::size_t file_size_bytes = [&] {
                struct stat st{};
                fstat(fd, &st);

                return static_cast<std::size_t>(st.st_size);
            }();
            SPDLOG_DEBUG("File size: {} bytes.", file_size_bytes);

            if (file_size_bytes % my_page_size_bytes != 0)
                throw std::runtime_error("File size must be multiple of type size and page size!");

            const auto requested_size_bytes = std::max(file_size_bytes, my_page_size_bytes);
            capacity_ = requested_size_bytes / sizeof(T);

            if (file_size_bytes != requested_size_bytes)
                std::ignore = ::ftruncate(fd, static_cast<std::int64_t>(requested_size_bytes));

            void* ptr = ::mmap(nullptr, requested_size_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            if (ptr == MAP_FAILED)
                throw std::system_error(errno, std::generic_category(), "mmap");

            data = static_cast<std::byte*>(ptr);
            if (file_size_bytes == 0)
                get_header().n_items = zero_offset_in_elems;

            SPDLOG_DEBUG("Number of items already stored on the disk (excluding header) : {}.", size());
        }

        mmaped_vector(const mmaped_vector&) = delete;

        mmaped_vector& operator=(const mmaped_vector&) = delete;

        mmaped_vector(mmaped_vector&& other) noexcept {
            this->fd = std::exchange(other.fd, -1);
            this->capacity_ = std::exchange(other.capacity_, 0);
            this->data = std::exchange(other.data, nullptr);
        }

        mmaped_vector& operator=(mmaped_vector&& other) noexcept {
            if (this != &other) {
                close();
                this->fd = std::exchange(other.fd, 0);
                this->capacity_ = std::exchange(other.capacity_, 0);
                this->data = std::exchange(other.data, nullptr);
            }
            return *this;
        }

        [[nodiscard]] auto& operator[](this auto& self, const std::size_t index) noexcept {
            return *(self.begin() + index);
        }

        [[nodiscard]] auto& at(this auto& self, const std::size_t index) {
            if (index >= self.size())
                throw std::out_of_range("index out of range");
            return self[index];
        }

        void push_back(const T& item) {
            if (capacity() == size())
                expand_storage();

            if (capacity() == size()) [[unlikely]]
                throw std::runtime_error("Unable to expand storage");

            std::memcpy(data + get_header().n_items * sizeof(T), &item, sizeof(T));
            get_header().n_items += 1;
        }

        void pop_back() noexcept {
            get_header().n_items -= 1;
            std::memset(&this->operator[](size()), '\0', sizeof(T));
        }

        [[nodiscard]] T& back() {
            if (size() == 0)
                throw std::runtime_error("Can't select final element when the size is 0!");
            return at(size() - 1);
        }

        [[nodiscard]] auto size() const noexcept {
            return get_header().n_items - zero_offset_in_elems;
        }

        [[nodiscard]] auto capacity() const noexcept {
            return capacity_ - zero_offset_in_elems;
        }

        [[nodiscard]] bool empty() const noexcept {
            return size() == 0;
        }

        void clear() noexcept {
            const auto old_size = size();
            get_header().n_items = zero_offset_in_elems;
            std::memset(data + sizeof(header), '\0', old_size * sizeof(T));
        }

        auto begin(this auto& self) noexcept { return reinterpret_cast<T*>(self.data + zero_offset_in_elems * sizeof(T)); }
        auto end(this auto& self) noexcept { return reinterpret_cast<T*>(self.data + zero_offset_in_elems * sizeof(T)) + self.size(); }

        void sync() {
            if (!data) return;
            if (::msync(data, capacity_ * sizeof(T), MS_ASYNC) != 0)
                throw std::system_error(errno, std::generic_category(), "msync failed");
        }

        ~mmaped_vector() {
            close<false>();
        }

    private:
        static std::size_t get_my_page_size_bytes() noexcept {
            return std::lcm(impl::page_size, sizeof(T));
        }

        template <bool throw_on_error=true>
        void close() noexcept(!throw_on_error) {
            if (data) {
                sync();
                if (::munmap(data, capacity_ * sizeof(T)) != 0)
                    if constexpr (throw_on_error)
                        throw std::system_error(errno, std::generic_category(), "munmap failed");
            }
            capacity_ = 0;
            fd = -1;
            data = nullptr;
        }

        void expand_storage() {
            const auto old_length = capacity_ * sizeof(T);
            const auto new_length = old_length + get_my_page_size_bytes();
            if (::ftruncate(fd, static_cast<std::int64_t>(new_length)) != 0)
                throw std::system_error(errno, std::generic_category(), "ftruncate failed");
            const auto new_addr = mremap(static_cast<void*>(data), old_length, new_length, MREMAP_MAYMOVE);
            if (new_addr == MAP_FAILED)
                throw std::system_error(errno, std::generic_category(), "mremap failed");
            data = static_cast<std::byte*>(new_addr);
            capacity_ = new_length / sizeof(T);
        }

        auto& get_header(this auto&& self) noexcept {
            using header_t = std::conditional_t<
                std::is_const_v<std::remove_reference_t<decltype(self)>>,
                    const header,
                    header
                >;

            return *reinterpret_cast<header_t*>(self.data);
        }

        static constexpr auto zero_offset_in_elems = sizeof(header) / sizeof(T);

        std::byte* data = nullptr;
        int fd = -1;
        std::size_t capacity_ = 0;
    };
}
