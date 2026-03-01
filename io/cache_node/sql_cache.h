#pragma once
#include "../sql/sqlite.h"

namespace io_utils {
    template <impl::is_db_table_node T>
    class sqlite_cache {
        sqlite_store<T> sql;
    public:
        sqlite_cache(const std::filesystem::path& db_path, std::string table_name) : sql(db_path, std::move(table_name)) {

        }

        bool contains(const T& val) const {
            return sql.exists(val);
        }

        std::optional<T> get(const T& val) {
            return sql.at(val);
        }

        void remove(const T& val) {
            sql.erase(val);
        }

        void clear() {
            sql.clear();
        }

        template <bool force=false>
        void insert(const T& val) {
            if constexpr (force)
                sql.upsert(val);
            else {
                if (sql.exists(val))
                    return;
                sql.insert(val);
            }
        }

        bool empty() const {
            return sql.empty();
        }

        [[nodiscard]] std::size_t size() const {
            return sql.size();
        }

        auto begin() const {
            class iterator {
            public:
                explicit iterator(const sqlite_store<T>& store)
                    : gen_(store.read()),
                      it_(gen_.begin()) {}

                const T& operator*() { return *it_; }

                iterator& operator++() {
                    ++it_;
                    return *this;
                }

                bool operator==(std::default_sentinel_t s) const {
                    return it_ == s;
                }

            private:
                std::generator<T> gen_;                // owns coroutine frame
                std::remove_cvref_t<decltype(gen_.begin())> it_;       // points into it
            };
            return iterator(sql);
        }

        static auto end() {
            return std::default_sentinel_t{};
        }
    };
}
