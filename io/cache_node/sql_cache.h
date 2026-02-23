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

        std::optional<T> get(const T& val) noexcept {
            return sql.get(val);
        }

        void remove(const T& val) {
            sql.remove(val);
        }

        void clear() {
            sql.remove_all();
        }

        template <bool force=false>
        void insert(const T& val) {
            if constexpr (force)
                sql.remove(val);
            else {
                if (sql.exists(val))
                    return;
            }

            sql.insert(val);
        }

        bool empty() const {
            return size() == 0;
        }

        [[nodiscard]] std::size_t size() const {
            return sql.size();
        }

        auto begin() const {
            return sql.begin();
        }

        auto end() const {
            return sql.end();
        }
    };
}
