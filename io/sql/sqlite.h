#pragma once
#include "impl.h"
#include "../../utils/floating.h"
#include "../../utils/concepts.h"
#include <sqlite3.h>
#include <ranges>
#include <filesystem>
#include <generator>
#include <format>
#include <spdlog/spdlog.h>

namespace io_utils::impl {
    enum class sqlite_data_type {
        INTEGER,
        REAL,
        TEXT,
        BLOB
    };

    template <typename T>
    constexpr T deserialize(sqlite3_stmt* stmt, int counter) {
        static constexpr auto is_type_nullable = utils::is_nullable_v<T>;
        using underlying_type = utils::underlying_type_t<T>;

        if (sqlite3_column_type(stmt, counter) == SQLITE_NULL) {
            if constexpr (!is_type_nullable)
                throw std::runtime_error("Got the null value for a non nullable type");
            else if constexpr (utils::is_optional_v<T>)
                return std::nullopt;
            else if constexpr (utils::is_unique_ptr_v<T>)
                return nullptr;
            else {
                constexpr std::string_view error = std::define_static_string("Dev error: Got a nullable type that is not yet covered: " + std::string(std::meta::display_string_of(^^T)));
                static_assert(false, error);
                std::unreachable();
            }
        }

        if constexpr (static constexpr auto data_type = utils::impl::get_data_type<T>(); data_type == utils::data_type::INT) {
            // SQLITE ONLY SUPPORTS VALUES UPTO 64-bit signed integers.
            if constexpr (std::same_as<std::uint64_t, underlying_type>)
                static_assert(false, "uint64_t is not a supported column in sqlite. Consider using other types!");
            const std::int64_t value = sqlite3_column_int64(stmt, counter);
            if constexpr (std::same_as<std::int64_t, underlying_type>)
                return value;
            constexpr static std::int64_t type_min_value = std::numeric_limits<underlying_type>::min();
            constexpr static std::int64_t type_max_value = std::numeric_limits<underlying_type>::max();
            if (value < type_min_value || value > type_max_value)
                throw std::runtime_error("The stored value is outside the bounds of queried integer type");
            return static_cast<underlying_type>(value);
        } else if constexpr (data_type == utils::data_type::BOOL) {
            const auto value = deserialize<std::int64_t>(stmt, counter);
            return static_cast<bool>(value);
        } else if constexpr (data_type == utils::data_type::CHAR) {
            if (auto str = deserialize<std::string>(stmt, counter); str.size() != 1)
                throw std::runtime_error(std::format("Expected to parse the following value as char at column {}: {}", counter, str));
            else
                return str[0];
        } else if constexpr (data_type == utils::data_type::STRING) {
            if (const unsigned char* textPtr = sqlite3_column_text(stmt, counter); textPtr)
                return std::string(reinterpret_cast<const char*>(textPtr));
            return std::string("");
        } else if constexpr (data_type == utils::data_type::ENUM) {
            return utils::get_enum<underlying_type>(deserialize<std::string>(stmt, counter));
        } else if constexpr (data_type == utils::data_type::DOUBLE) {
            const double value = sqlite3_column_double(stmt, counter);
            if constexpr (std::same_as<float, underlying_type>) {
                if (!utils::lossless_double_to_float(value))
                    throw std::runtime_error(std::string("Can't represent the value ") + std::to_string(value) + " to floating type!");
                return static_cast<float>(value);
            }
            return value;
        } else if constexpr (data_type == utils::data_type::DATE) {
            const auto value = deserialize<std::int64_t>(stmt, counter);
            const auto year = static_cast<int>(value / 10000);
            const auto month = static_cast<int>((value / 100) % 100);
            const auto day = static_cast<int>(value % 100);
            return std::chrono::year{year} / month / day;
        } else if constexpr (data_type == utils::data_type::TIME) {
            const auto value = deserialize<std::int64_t>(stmt, counter);
            const auto hour = static_cast<int>(value / 10000);
            const auto min = static_cast<int>((value / 100) % 100);
            const auto sec = static_cast<int>(value % 100);
            return std::chrono::hh_mm_ss(std::chrono::hours{hour} + std::chrono::minutes{min} + std::chrono::seconds{sec});
        } else if constexpr (data_type == utils::data_type::DATETIME) {
            const auto value = deserialize<std::int64_t>(stmt, counter);
            return T(std::chrono::nanoseconds(value));
        } else {
            constexpr std::string_view error = std::define_static_string("Type not supported: " + std::string(std::meta::display_string_of(^^T)));
            static_assert(false, error);
            std::unreachable();
        }
    }

    template <typename T>
    constexpr void serialize(sqlite3_stmt* stmt, const T& val, int counter) {
        if constexpr (utils::is_nullable_v<T>) {
            if constexpr (utils::is_optional_v<T>) {
                if (val == std::nullopt)
                    serialize(stmt, std::nullopt, counter);
                else
                    serialize(stmt, *val, counter);
            } else if constexpr (utils::is_unique_ptr_v<T>) {
                if (val == nullptr)
                    serialize(stmt, nullptr, counter);
                else
                    serialize(stmt, *val, counter);
            } else if constexpr (std::same_as<T, std::nullopt_t> || std::same_as<T, std::nullptr_t>) {
                sqlite3_bind_null(stmt, counter);
            } else {
                constexpr std::string_view error = std::define_static_string("Dev error: Got a nullable type that is not yet covered: " + std::string(std::meta::display_string_of(^^T)));
                static_assert(false, error);
                std::unreachable();
            }
        } else {
            if constexpr (constexpr auto data_type = utils::impl::get_data_type<T>(); data_type == utils::data_type::INT) {
                if constexpr (std::same_as<std::uint64_t, T>)
                    static_assert(false, "uint64_t is not a supported column in sqlite. Consider using other types!");
                sqlite3_bind_int64(stmt, counter, val);
            } else if constexpr (data_type == utils::data_type::NULL_VALUE)
                sqlite3_bind_null(stmt, counter);
            else if constexpr (data_type == utils::data_type::BOOL)
                sqlite3_bind_int64(stmt, counter, val ? 1 : 0);
            else if constexpr (data_type == utils::data_type::CHAR)
                sqlite3_bind_text(stmt, counter, std::format("'{}'", val).data(), -1, SQLITE_TRANSIENT);
            else if constexpr (data_type == utils::data_type::DOUBLE)
                sqlite3_bind_double(stmt, counter, val);
            else if constexpr (data_type == utils::data_type::STRING)
                sqlite3_bind_text(stmt, counter, val.data(), -1, SQLITE_TRANSIENT);
            else if constexpr (data_type == utils::data_type::ENUM)
                sqlite3_bind_text(stmt, counter, utils::get_enum_name(val).data(), -1, SQLITE_TRANSIENT);
            else if constexpr (data_type == utils::data_type::DATE)
                serialize(stmt, static_cast<int>(val.year()) * 10000 + static_cast<int>(static_cast<unsigned>(val.month())) * 100 + static_cast<int>(static_cast<unsigned>(val.day())), counter);
            else if constexpr (data_type == utils::data_type::TIME)
                serialize(stmt, val.hours().count() * 10000 + val.minutes().count() * 100 + val.seconds().count(), counter);
            else if constexpr (data_type == utils::data_type::DATETIME)
                serialize(stmt, std::chrono::duration_cast<std::chrono::nanoseconds>(val.time_since_epoch()).count(), counter);
            else {
                constexpr std::string_view error = std::define_static_string("Type not supported: " + std::string(std::meta::display_string_of(^^T)));
                static_assert(false, error);
            }
        }
    }

    template <db_col_type col_type, is_db_table_node T>
    constexpr auto get_sqlite_col_info() {
        auto col_infos = get_col_info<col_type, T>();
        const auto has_id = std::ranges::any_of(col_infos, [](const auto& x) {
            return x.col_name == "id";
        });
        const auto has_index = std::ranges::any_of(col_infos, [](const auto& x) {
            return x.col_name == "index";
        });
        constexpr static auto attrs = std::define_static_array(get_member_attributes(^^T));
        constexpr static auto has_transform = std::ranges::any_of(attrs, [](const auto& x) {
            return x == db_attr::INDEX_COLUMN_NAME_AS_ID;
        });

        if (has_index) {
            if (!has_transform || has_id)
                throw std::logic_error("The db_table has an index column, but INDEX_COLUMN_NAME_AS_ID is not specified as struct attribute, or another member named 'id' exists.");
            for (auto& col_info: col_infos)
                if (col_info.col_name == "index")
                    col_info.col_name = "id";
        }

        return col_infos;
    }

    template <is_db_table_node T>
    static consteval auto get_key_col_names() {
        constexpr auto size = (impl::get_sqlite_col_info<db_col_type::KEY, T>()
                                                | std::views::transform(&db_col_info::col_name)
                                                | std::ranges::to<std::vector>()).size();
        const auto arr = impl::get_sqlite_col_info<db_col_type::KEY, T>()
                                                | std::views::transform(&db_col_info::col_name)
                                                | std::ranges::to<std::vector>();

        std::array<std::string_view, size> res;
        template for (constexpr auto I: utils::get_range_array<size>())
            res[I] = arr[I];
        return res;
    }

    static constexpr sqlite_data_type get_db_data_type_to_store(utils::data_type dt) {
        switch (dt) {
            case utils::data_type::NULL_VALUE:
            case utils::data_type::BOOL:
            case utils::data_type::INT:
            case utils::data_type::DATE:
            case utils::data_type::TIME:
            case utils::data_type::DATETIME:
                return sqlite_data_type::INTEGER;
            case utils::data_type::DOUBLE:
                return sqlite_data_type::REAL;
            case utils::data_type::CHAR:
            case utils::data_type::STRING:
            case utils::data_type::ENUM:
                return sqlite_data_type::TEXT;
            default:
                throw std::runtime_error("Got invalid db data type!");
        }
    }

    static std::optional<std::string> fast_execute(sqlite3* db, std::string_view command) {
        SPDLOG_DEBUG("Running the following query on SQLite database: '{}'", command);
        char* errMsg = nullptr;
        if (const auto rc = sqlite3_exec(db, command.data(), nullptr, nullptr, &errMsg); rc != SQLITE_OK) {
            auto error = std::string(errMsg);
            SPDLOG_ERROR("{}", error);
            sqlite3_free(errMsg);
            return error;
        }
        return std::nullopt;
    }

    constexpr auto parse_create_table(std::string_view sql) {
        struct sqlite_col_info {
            sqlite_data_type data_type;
            bool is_null;
            std::string_view col_name;
            std::vector<std::string_view> valid_values; // For enum or constraints
            bool is_pk;
        };

        constexpr auto split_columns = [](std::string_view body) {
            std::vector<std::string_view> cols;
            size_t start = 0;
            int paren = 0;

            for (size_t i = 0; i < body.size(); ++i) {
                if (body[i] == '(') paren++;
                else if (body[i] == ')') paren--;
                else if (body[i] == ',' && paren == 0) {
                    cols.emplace_back(body.substr(start, i - start));
                    start = i + 1;
                }
            }

            cols.emplace_back(body.substr(start));
            return cols;
        };

        constexpr auto parse_enum_values = [](std::string_view s) {
            std::vector<std::string_view> vals;
            auto open = s.find('(');
            auto close = s.rfind(')');
            if (open == std::string_view::npos || close == std::string_view::npos)
                return vals;

            const auto inner = s.substr(open + 1, close - open - 1);
            size_t start = 0;

            for (size_t i = 0; i <= inner.size(); ++i) {
                if (i == inner.size() || inner[i] == ',') {
                    auto val = inner.substr(start, i - start);
                    while (!val.empty() && std::isspace(val.front())) val.remove_prefix(1);
                    while (!val.empty() && std::isspace(val.back())) val.remove_suffix(1);
                    if (!val.empty() && val.front() == '\'') val.remove_prefix(1);
                    if (!val.empty() && val.back() == '\'') val.remove_suffix(1);
                    vals.push_back(val);
                    start = i + 1;
                }
            }
            return vals;
        };

        std::vector<sqlite_col_info> result;

        const auto start = sql.find('(');
        const auto end = sql.rfind(')');
        if (start == std::string_view::npos || end == std::string_view::npos)
            return result;

        for (auto col_def : split_columns(sql.substr(start + 1, end - start - 1))) {
            {
                auto local_copy = std::string(col_def);
                utils::trim(local_copy);
                if (local_copy.starts_with("PRIMARY KEY")) {
                    const auto _start = local_copy.find('(');
                    const auto _end = local_copy.rfind(')');
                    for (const auto name: utils::split_views(local_copy.substr(_start + 1, _end - _start - 1), ", ")) {
                        for (auto& existing_entry: result)
                            if (existing_entry.col_name == name)
                                existing_entry.is_pk = true;
                    }
                    break;
                }
            }

            std::string def(col_def);
            std::string upper = def;
            std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);

            // skip table constraints
            if (upper.find("PRIMARY KEY") == 0 ||
                upper.find("FOREIGN KEY") == 0)
                continue;

            std::istringstream iss(def);
            std::string name, type;
            iss >> name >> type;

            sqlite_col_info col;
            col.col_name = col_def.substr(col_def.find(name), name.size());
            col.data_type = utils::get_enum<sqlite_data_type>(type);

            if (upper.find("NOT NULL") != std::string::npos)
                col.is_null = false;
            else
                col.is_null = true;

            if (upper.find("PRIMARY KEY") != std::string::npos)
                col.is_pk = true;
            else
                col.is_pk = false;

            // CHECK (... IN (...))
            if (auto check_pos = upper.find("CHECK"); check_pos != std::string::npos) {
                auto values = col_def.substr(check_pos + 6);
                values = values.substr(0, values.size() - 1);
                col.valid_values = parse_enum_values(values);
            }

            // ENUM(...)
            if (auto enum_pos = upper.find("ENUM"); enum_pos != std::string::npos)
                col.valid_values = parse_enum_values(col_def.substr(enum_pos));

            result.push_back(col);
        }

        return result;
    }

    constexpr std::optional<std::string> is_table_valid(std::string_view sql, std::string_view create_table) {
        auto cols_info = parse_create_table(create_table);
        const auto parsed = parse_create_table(sql);
        if (parsed.size() != cols_info.size())
            return std::format("Expected the number of columns to be: {}, but SQLite table have {} columns", cols_info.size(), parsed.size());
        for (const auto& entry: parsed) {
            const auto it = std::find_if(cols_info.begin(), cols_info.end(), [&](const auto& info) {
                return info.col_name == entry.col_name;
            });
            if (it == cols_info.end())
                return std::format("Could not find the column name in the user provided struct: {}", entry.col_name);
            const auto& col_info = *it;

            if (col_info.data_type != entry.data_type)
                return std::format("{}: Mismatch in data types of SQLite database ({}) and C++ struct ({})", entry.col_name, utils::get_enum_name(entry.data_type), utils::get_enum_name(col_info.data_type));

            if (col_info.is_null != entry.is_null)
                return std::format("{}: Mismatch in nullability of SQLite database ({}) and C++ struct ({})", entry.col_name, entry.is_null, col_info.is_null);

            std::set<std::string_view> valid_from_sql, valid_from_cpp;
            valid_from_sql.insert_range(std::ranges::subrange(entry.valid_values.begin(), entry.valid_values.end()));
            valid_from_cpp.insert_range(std::ranges::subrange(col_info.valid_values.begin(), col_info.valid_values.end()));
            if (valid_from_sql.size() != valid_from_cpp.size())
                return std::format("{}: Mismatch in valid values of SQLite database ({}) and C++ struct ({})", entry.col_name, entry.valid_values, col_info.valid_values);
            for (auto& x: valid_from_sql)
                valid_from_cpp.erase(x);
            if (!valid_from_cpp.empty())
                return std::format("{}: Mismatch in valid values of SQLite database ({}) and C++ struct ({})", entry.col_name, entry.valid_values, col_info.valid_values);

            if (col_info.is_pk != entry.is_pk)
                return std::format("{}: Mismatch in Primary Key values of SQLite database ({}) and C++ struct ({})", entry.col_name, entry.is_pk, col_info.is_pk);
        }

        return std::nullopt;
    }
}

namespace io_utils {
    template <impl::is_db_table_node T, utils::fixed_string str_name>
    struct db_expr_node : utils::expr<db_expr_node<T, str_name>> {
        constexpr static auto node_data_type = [] {
            using namespace std::string_literals;
            for (auto& value: impl::get_col_info<impl::db_col_type::ALL, T>())
                if (value.col_name == std::string_view(str_name))
                    return value.data_type;

            throw std::runtime_error(std::format("Could not determine the column type for {}::{}", std::meta::identifier_of(^^T), std::string_view(str_name)));
        }();
        constexpr static auto str_name_ = [] {
            using namespace std::string_literals;
            auto targets = impl::get_sqlite_col_info<impl::db_col_type::ALL, T>();
            auto source = impl::get_col_info<impl::db_col_type::ALL, T>();
            for (std::size_t i = 0; i < source.size(); ++i)
                if (source[i].col_name == std::string_view(str_name))
                    return targets[i].col_name;

            throw std::runtime_error("Could not find the column name!"s + std::string_view(str_name));
        }();
    };
}

namespace io_utils::impl {
    enum class query_statement_type {
        SELECT,
        DELETE
    };

    class statement {
        sqlite3_stmt* stmt = nullptr;
        friend class bulk_statement;
    public:
        explicit statement(sqlite3* db, std::string_view command, const auto&... binds) {
            SPDLOG_DEBUG("Preparing the following query on SQLite database: '{}'", command);
            if constexpr (sizeof...(binds) > 0)
                SPDLOG_DEBUG("Query Params: '{}'", utils::format_join("', '", binds...));
            using namespace std::string_literals;

            if (auto rc = sqlite3_prepare_v2(db, command.data(), -1, &stmt, nullptr); rc != SQLITE_OK)
                throw std::runtime_error(std::format("Failed to prepare statement ({}): {}", command, sqlite3_errmsg(db)));
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
            template for (int counter = 1; const auto bind: { binds... }) {
#pragma GCC diagnostic pop
                impl::serialize(stmt, bind, counter++);
            }
        }

        constexpr statement(statement&) = delete;
        constexpr statement(statement&& other) noexcept {
            this->stmt = std::exchange(other.stmt, nullptr);
        }
        constexpr statement& operator=(const statement&) = delete;
        constexpr statement& operator=(statement&& other) noexcept {
            this->stmt = std::exchange(other.stmt, nullptr);
            return *this;
        }

        template <is_db_table_node T>
        std::generator<T> execute() {
            SPDLOG_DEBUG("Running the query");
            T val{};
            while (true) {
                if (const auto result = sqlite3_step(stmt); result == SQLITE_ROW) {
                    auto& [...members] = val;
                    template for (int counter = 0; auto& member: {members...}) {
                        member = impl::deserialize<std::remove_cvref_t<decltype(member)>>(stmt, counter++);
                    }
                    co_yield val;
                } else if (result != SQLITE_DONE) {
                    std::string error = std::format("Execution failed: {}", sqlite3_errmsg(sqlite3_db_handle(stmt)));
                    SPDLOG_ERROR(error);
                    throw std::runtime_error(error);
                } else {
                    break;
                }
            }
        }

        void execute() {
            if (const auto rc = sqlite3_step(stmt); rc != SQLITE_DONE) {
                std::string error = std::format("Execution failed: {}", sqlite3_errmsg(sqlite3_db_handle(stmt)));
                SPDLOG_ERROR(error);
                throw std::runtime_error(std::move(error));
            }
        }

        constexpr ~statement() {
            if (stmt != nullptr)
                sqlite3_finalize(stmt);
            stmt = nullptr;
        }
    };

    class bulk_statement {
        sqlite3* db = nullptr;
        enum class current_state {
            NOT_ACTIVE,
            ERROR,
            OK
        };
        current_state state = current_state::NOT_ACTIVE;
    public:
        explicit bulk_statement(sqlite3* db_) : db{db_} {
            SPDLOG_DEBUG("Preparing the BULK query on sqlite database");
            if (const auto res = fast_execute(db, "BEGIN TRANSACTION;"); res.has_value())
                throw std::runtime_error(std::move(*res));
            state = current_state::OK;
        }

        constexpr bulk_statement(bulk_statement&) = delete;
        constexpr bulk_statement(bulk_statement&& other) noexcept {
            this->db = std::exchange(other.db, nullptr);
            this->state = std::exchange(other.state, current_state::NOT_ACTIVE);
        }
        constexpr bulk_statement& operator=(const bulk_statement&) = delete;
        constexpr bulk_statement& operator=(bulk_statement&& other) noexcept {
            this->db = std::exchange(other.db, nullptr);
            this->state = std::exchange(other.state, current_state::NOT_ACTIVE);
            return *this;
        }

        void execute(std::string_view command, const auto&... binds) {
            if (state == current_state::ERROR)
                throw std::runtime_error("State was not reset from previous error!");

            try {
                statement(db, command, binds...).execute();
            } catch (...) {
                state = current_state::ERROR;
                throw;
            }
            state = current_state::OK;
        }

        void reset_state_to_ok() {
            state = current_state::OK;
        }

        std::optional<std::string> finalize() noexcept {
            if (state == current_state::NOT_ACTIVE)
                return std::nullopt;
            if (state == current_state::ERROR) {
                SPDLOG_WARN("Rolling back BULK query on sqlite database");
                std::ignore = fast_execute(db, "ROLLBACK;");
                state = current_state::NOT_ACTIVE;
                return std::nullopt;
            }

            SPDLOG_DEBUG("Commiting BULK query on sqlite database");
            if (auto err_str = fast_execute(db, "COMMIT;"); err_str.has_value()) {
                state = current_state::ERROR;
                return err_str;
            }

            state = current_state::NOT_ACTIVE;
            return std::nullopt;
        }

        ~bulk_statement() {
            if (state == current_state::OK)
                if (auto res = finalize(); res.has_value())
                    SPDLOG_ERROR("Commit failed: {}", *res);

            if (state == current_state::ERROR) {
                // if rollback failed, close db
                if (finalize().has_value()) {
                    SPDLOG_ERROR("Rolling back failed! Closing the database connection to avoid further damage");
                    sqlite3_close(db);
                }
            }
            db = nullptr;
        }
    };

    struct sql_builder {
        template <typename T, utils::fixed_string str_name>
        constexpr static std::string operator()(const utils::property<T, str_name>&) {
            return sql_builder{}(io_utils::db_expr_node<T, str_name>{});
        }

        template <is_db_table_node T, utils::fixed_string str_name>
        constexpr static std::string operator()(const db_expr_node<T, str_name>& v) {
            return std::string(v.str_name_);
        }

        template <typename T>
        constexpr static std::string operator()(const utils::value<T>&) {
            return "?";
        }

        template <typename T, utils::unary_op operation>
        constexpr static std::string operator()(const utils::unary_operation<T, operation>& v) {
            if constexpr (operation == utils::unary_op::BOOL_NEGATE) {
                constexpr static auto underlying_operation = v.down_.get_operation();
                using underlying_op_type = std::remove_cvref_t<decltype(underlying_operation)>;
                constexpr static auto pass_down_not_op = [] {
                    if constexpr (std::same_as<underlying_op_type, utils::binary_op>) {
                        template for (constexpr auto op: {utils::binary_op::LIKE, utils::binary_op::EQUALS, utils::binary_op::NOT_EQUALS})
                            if constexpr (underlying_operation == op)
                                return true;
                    }
                    else if constexpr (std::same_as<underlying_op_type, utils::mulary_op>)
                        return underlying_operation == utils::mulary_op::BETWEEN || underlying_operation == utils::mulary_op::IN;
                    return false;
                }();
                if constexpr (pass_down_not_op)
                    return v.down_.visit(sql_builder{}, true);
                else
                    return std::string("(NOT ") + v.down_.visit(sql_builder{}) + ")";
            }
            else if constexpr (operation == utils::unary_op::MINUS)
                return std::string("(- ") + v.down_.visit(sql_builder{}) + ")";
            else {
                static_assert(false, std::string("Invalid operation passed: ") + utils::to_string(operation));
                std::unreachable();
            }
        }

        template <typename L, typename R, utils::binary_op operation>
        constexpr static std::string operator()(const utils::binary_operation<L, R, operation>& v, bool not_op_applied=false) {
            if constexpr (operation == utils::binary_op::PLUS)
                return std::string("(") + v.left_.visit(sql_builder{}) + " + " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::MINUS)
                return std::string("(") + v.left_.visit(sql_builder{}) + " - " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::MULTIPLY)
                return std::string("(") + v.left_.visit(sql_builder{}) + " * " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::DIVIDE)
                return std::string("(") + v.left_.visit(sql_builder{}) + " / " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::LIKE) {
                if (not_op_applied)
                    return std::string("(") + v.left_.visit(sql_builder{}) + " NOT LIKE " + v.right_.visit(sql_builder{}) + ")";
                return std::string("(") + v.left_.visit(sql_builder{}) + " LIKE " + v.right_.visit(sql_builder{}) + ")";
            }
            else if constexpr (operation == utils::binary_op::EQUALS || operation == utils::binary_op::NOT_EQUALS) {
                if (not_op_applied ^ (operation == utils::binary_op::EQUALS)) {
                    if constexpr (v.right_.get_node_data_type() == utils::data_type::NULL_VALUE)
                        return std::string("(") + v.left_.visit(sql_builder{}) + " IS NULL)";
                    return std::string("(") + v.left_.visit(sql_builder{}) + " == " + v.right_.visit(sql_builder{}) + ")";
                }
                if constexpr (v.right_.get_node_data_type() == utils::data_type::NULL_VALUE)
                    return std::string("(") + v.left_.visit(sql_builder{}) + " IS NOT NULL)";
                return std::string("(") + v.left_.visit(sql_builder{}) + " <> " + v.right_.visit(sql_builder{}) + ")";
            }
            else if constexpr (operation == utils::binary_op::GREATER_THAN)
                return std::string("(") + v.left_.visit(sql_builder{}) + " > " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::LESS_THAN)
                return std::string("(") + v.left_.visit(sql_builder{}) + " < " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::GREATER_THAN_OR_EQUALS)
                return std::string("(") + v.left_.visit(sql_builder{}) + " >= " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::LESS_THAN_OR_EQUALS)
                return std::string("(") + v.left_.visit(sql_builder{}) + " <= " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::AND)
                return std::string("(") + v.left_.visit(sql_builder{}) + " AND " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::OR)
                return std::string("(") + v.left_.visit(sql_builder{}) + " OR " + v.right_.visit(sql_builder{}) + ")";
            else if constexpr (operation == utils::binary_op::MOD)
                return std::string("(") + v.left_.visit(sql_builder{}) + " % " + v.right_.visit(sql_builder{}) + ")";
            else {
                static_assert(false, std::string("Invalid operation passed: ") + utils::to_string(operation));
                std::unreachable();
            }
        }

        template <utils::mulary_op operation, typename... Ts>
        constexpr static std::string operator()(const utils::mulary_operation<operation, Ts...>& v, bool not_op_applied=false) {
            const auto& [...vals] = v.values_;
            const auto output = std::array{vals.visit(sql_builder{})...};
            if constexpr (operation == utils::mulary_op::BETWEEN) {
                static_assert(sizeof...(Ts) == 3);
                return std::string("(") + output[0] + (not_op_applied ? " NOT BETWEEN " : " BETWEEN ") + output[1] + " AND " + output[2] + ")";
            } else if constexpr (operation == utils::mulary_op::IN) {
                static_assert(sizeof...(Ts) >= 3);
                return std::string("(") + output[0] + (not_op_applied ? " NOT IN (" : " IN (") + utils::join(std::span(output).subspan(1), ", ") + "))";
            } else {
                static_assert(false, std::string("Invalid operation passed: ") + utils::to_string(operation));
                std::unreachable();
            }
        }
    };

    struct value_extractor {
        template <typename T, utils::fixed_string str_name>
        constexpr static auto operator()(const utils::property<T, str_name>&) {
            return std::make_tuple();
        }

        template <is_db_table_node T, utils::fixed_string str_name>
        constexpr static auto operator()(const db_expr_node<T, str_name>&) {
            return std::make_tuple();
        }

        template <typename T>
        constexpr static auto operator()(const utils::value<T>& v) {
            if constexpr (utils::value<T>::node_data_type == utils::data_type::NULL_VALUE)
                return std::make_tuple();
            else
                return std::make_tuple(v.value_);
        }

        template <typename T, utils::unary_op op>
        constexpr static auto operator()(const utils::unary_operation<T, op>& v) {
            return v.down_.visit(value_extractor{});
        }

        template <typename L, typename R, utils::binary_op op>
        constexpr static auto operator()(const utils::binary_operation<L, R, op>& v) {
            return std::tuple_cat(v.left_.visit(value_extractor{}), v.right_.visit(value_extractor{}));
        }

        template <utils::mulary_op op, typename... Ts>
        constexpr static auto operator()(const utils::mulary_operation<op, Ts...>& v) {
            const auto& [...vals] = v.values_;
            return std::tuple_cat(vals.visit(value_extractor{})...);
        }
    };

    constexpr bool is_valid_table_name(std::string_view table_name) {
        if (table_name.empty())
            return false;

        static constexpr auto is_alpha = [](char c) {
            if consteval {
                if (c >= 'a' && c <= 'z')
                    return true;
                if (c >= 'A' && c <= 'Z')
                    return true;
                return false;
            }
            return static_cast<bool>(std::isalpha(c));
        };

        static constexpr auto is_alnum = [](char c) {
            if consteval {
                if (is_alpha(c) || (c >= '0' && c <= '9'))
                    return true;
                return false;
            }
            return static_cast<bool>(std::isalnum(c));
        };

        if (table_name[0] != '_' && !is_alpha(table_name[0]))
            return false;

        return std::ranges::all_of(table_name, [](char c) { return c == '_' || is_alnum(c); });
    }

    template <is_db_table_node T>
    constexpr std::string get_create_table_if_exists_command(std::string_view table_name) {
        using namespace std::string_literals;
        static constexpr auto remaining = [] {
            std::string result = " (\n";
            const auto col_infos = get_sqlite_col_info<db_col_type::ALL, T>();
            for (const auto& col_info: col_infos) {
                result += std::string("\t") + std::string(col_info.col_name) + " " + utils::get_enum_name(get_db_data_type_to_store(col_info.data_type));
                if (!col_info.is_null)
                    result += " NOT NULL";
                if (!col_info.valid_values.empty()) {
                    result += " CHECK(" + std::string(col_info.col_name) + " IN (";
                    for (auto e: col_info.valid_values)
                        if (col_info.data_type == utils::data_type::STRING || col_info.data_type == utils::data_type::ENUM)
                            result += std::string("'") + e + "', ";
                        else
                            result += e;
                    result.pop_back();
                    result.pop_back();
                    result += "))";
                }
                result += ",\n";
            }

            result += "\tPRIMARY KEY (";
            for (const auto& col_info: col_infos)
                if (std::find(col_info.col_modifiers.begin(), col_info.col_modifiers.end(), db_attr::KEY) != col_info.col_modifiers.end())
                    result += std::string(col_info.col_name) + ", ";
            result.pop_back();
            result.pop_back();
            result += ")\n";
            result += ");";
            return std::define_static_string(result);
        }();
        const auto res = std::string("CREATE TABLE IF NOT EXISTS "s + table_name);
        return res + remaining;
    }

    template <is_db_table_node T>
    constexpr std::string get_insert_statement(std::string_view table_name) {
        using namespace std::string_literals;
        static constexpr auto remaining = [] {
            std::string result = " (";
            const auto col_infos = get_sqlite_col_info<db_col_type::ALL, T>();
            int count = 0;
            for (const auto& col_info: col_infos) {
                result += (count == 0 ? ""s : ", "s) + std::string(col_info.col_name);
                count++;
            }
            result += ") VALUES (";
            for (int i = 0; i < count - 1; ++i)
                result += "?, ";
            result += "?);";
            return std::define_static_string(result);
        }();
        const auto res = std::string("INSERT INTO "s + table_name);
        return res + remaining;
    }

    template <is_db_table_node T>
    constexpr std::string get_upsert_statement(std::string_view table_name) {
        using namespace std::string_literals;
        static constexpr auto remaining = [] {
            std::string result = " (";
            for (int count = 0; const auto& col_info: get_sqlite_col_info<db_col_type::ALL, T>())
                result += (count++ == 0 ? ""s : ", "s) + std::string(col_info.col_name);
            result += ") VALUES (";
            for (std::size_t i = 0; i < get_sqlite_col_info<db_col_type::ALL, T>().size() - 1; ++i)
                result += "?, ";
            result += "?) ON CONFLICT(";
            for (int count = 0; const auto& col_info: get_sqlite_col_info<db_col_type::KEY, T>())
                result += (count++ == 0 ? ""s : ", "s) + std::string(col_info.col_name);
            result += ") DO UPDATE SET ";
            for (int count = 0; const auto& col_info: get_sqlite_col_info<db_col_type::NON_KEY, T>())
                result += (count++ == 0 ? ""s : ", "s) + std::string(col_info.col_name) + " = excluded." + std::string(col_info.col_name);
            result += ';';
            return std::define_static_string(result);
        }();
        const auto res = std::string("INSERT INTO "s + table_name);
        return res + remaining;
    }

    template <is_db_table_node T, query_statement_type query_type, bool all=false>
    constexpr std::string get_broad_query_statement(std::string_view table_name) {
        using namespace std::string_literals;
        static constexpr auto remaining = [] {
            std::string statement = "";
            const auto key_cols_names = get_sqlite_col_info<db_col_type::KEY, T>()
                                                    | std::views::transform(&db_col_info::col_name)
                                                    | std::ranges::to<std::vector>();

            if constexpr (!all) {
                statement += " WHERE";
                for (int count = 0; auto& name: key_cols_names)
                    statement += (count++ == 0 ? " "s : " AND "s) + std::string(name) + " = ?";
            }

            if constexpr (query_type == query_statement_type::SELECT) {
                statement += " ORDER BY ";
                for (int count = 0; auto& name: key_cols_names)
                    statement += (count++ == 0 ? ""s : ", "s) + std::string(name);
            }

            return std::define_static_string(statement + ";");
        }();
        const auto statement = (query_type == query_statement_type::SELECT ? "SELECT *"s : "DELETE") + " FROM "s + table_name;
        return statement + remaining;
    }
}

namespace io_utils {
    template <impl::is_db_table_node T>
    struct sqlite_store {
    private:
        std::string table_name;
        sqlite3* db = nullptr;

        template <impl::is_db_table_node U>
        friend struct bulk_sqlite_inserter;
    public:
        explicit sqlite_store(const std::filesystem::path& db_path, std::string _table_name) : table_name(std::move(_table_name)) {
            SPDLOG_INFO("Opening the SQLite Database table '{}' at: {}", table_name, db_path.c_str());
            using namespace std::string_literals;
            const auto create_table_command = impl::get_create_table_if_exists_command<T>(this->table_name);

            struct [[=db_table{}]] sql_ret {
                [[=db_key{}]]
                std::string sql{};
            };

            if (!impl::is_valid_table_name(table_name))
                throw std::invalid_argument("Table name is not a valid sqlite table name: "s + table_name);

            if (sqlite3_open(db_path.c_str(), &db) != SQLITE_OK)
                throw std::runtime_error("Cannot open database: "s + sqlite3_errmsg(db));

            for (
                auto statement = impl::statement(db, std::string("SELECT sql FROM sqlite_schema WHERE name='") + table_name + "'"s);
                auto [sql]: statement.execute<sql_ret>()
            )
                if (auto res = impl::is_table_valid(sql, create_table_command); res.has_value())
                    throw std::runtime_error(*res);

            if (const auto res = impl::fast_execute(db, create_table_command.c_str()); res.has_value())
                throw std::runtime_error(*res);
        }

        sqlite_store(sqlite_store&) = delete;
        sqlite_store(sqlite_store&& other) noexcept : table_name(std::exchange(other.table_name, "")) {
            this->db = other.db;
            other.db = nullptr;
        }
        sqlite_store& operator=(const sqlite_store& other) = delete;
        sqlite_store& operator=(sqlite_store&& other) noexcept {
            this->db = other.db;
            this->table_name = other.table_name;
            other.db = nullptr;
            other.table_name = "";
            return *this;
        }

        std::optional<T> at(const T& val) const {
            const auto& [...members] = impl::get_cols<impl::db_col_type::KEY, T>(val);
            for (
                auto statement = impl::statement(db, impl::get_broad_query_statement<T, impl::query_statement_type::SELECT>(table_name), members...);
                auto ret: statement.execute<T>()
            )
                return ret;

            return std::nullopt;
        }

        std::size_t size() const {
            struct [[=db_table{}]] size_ret {
                [[=db_key{}]]
                std::int64_t size{};
            };

            for (
                auto statement = impl::statement(db, std::string("SELECT COUNT(*) FROM ") + table_name);
                auto [size]: statement.execute<size_ret>()
            )
                return static_cast<std::size_t>(size);

            return 0;
        }

        [[nodiscard]] bool empty() const {
            return size() == 0;
        }

        bool contains(const T& val) const {
            return at(val).has_value();
        }

        void insert(const T& val) {
            const auto& [...members] = impl::get_cols<impl::db_col_type::ALL, T>(val);
            impl::statement(db, impl::get_insert_statement<T>(table_name), members...).execute();
        }

        void upsert(const T& val) {
            const auto& [...members] = impl::get_cols<impl::db_col_type::ALL, T>(val);
            impl::statement(db, impl::get_upsert_statement<T>(table_name), members...).execute();
        }

        void erase(const T& val) {
            const auto& [...members] = impl::get_cols<impl::db_col_type::KEY, T>(val);
            impl::statement(db, impl::get_broad_query_statement<T, impl::query_statement_type::DELETE>(table_name), members...).execute();
        }

        void clear() {
            impl::statement(db, impl::get_broad_query_statement<T, impl::query_statement_type::DELETE, true>(table_name)).execute();
        }

        template <typename U>
        std::generator<T> read(const utils::expr<U>& expression) const requires (expression.get_node_data_type() == utils::data_type::BOOL)
        {
            using namespace std::string_literals;
            std::string query = std::format("SELECT * FROM {} WHERE {} ORDER BY ", table_name, expression.visit(impl::sql_builder{}));
            for (int count = 0; auto& name: impl::get_key_col_names<T>())
                query += (count++ == 0 ? ""s : ", "s) + std::string(name);

            const auto& [...entry] = expression.visit(impl::value_extractor{});

            for (auto statement = impl::statement(db, query + ";", entry...); auto res: statement.execute<T>())
                co_yield res;
        }

        std::generator<T> read() const {
            using namespace std::string_literals;
            std::string query = std::format("SELECT * FROM {} ORDER BY ", table_name);
            for (int count = 0; auto& name: impl::get_key_col_names<T>())
                query += (count++ == 0 ? ""s : ", "s) + std::string(name);

            for (auto statement = impl::statement(db, query + ";"); auto res: statement.execute<T>())
                co_yield res;
        }

        ~sqlite_store() {
            if (db) sqlite3_close(db);
            db = nullptr;
        }
    };

    template <impl::is_db_table_node T>
    struct bulk_sqlite_inserter {
        using difference_type = std::ptrdiff_t;

        constexpr explicit bulk_sqlite_inserter(sqlite_store<T>& store_) : store {&store_}, inserter(store_.db) {

        }

        bulk_sqlite_inserter(bulk_sqlite_inserter&) = delete;
        bulk_sqlite_inserter& operator=(const bulk_sqlite_inserter& other) = delete;
        bulk_sqlite_inserter(bulk_sqlite_inserter&& other) noexcept : store(std::exchange(other.store, nullptr)), inserter(std::move(other.inserter)) {
            this->closed = std::exchange(other.closed, true);
        }
        bulk_sqlite_inserter& operator=(bulk_sqlite_inserter&& other) noexcept {
            this->store = std::exchange(other.store, nullptr);
            this->inserter = std::move(other.inserter);
            this->closed = std::exchange(other.closed, true);
            return *this;
        }

        constexpr bulk_sqlite_inserter& operator++(int) { return *this; }
        constexpr bulk_sqlite_inserter& operator++() { return *this; }
        constexpr bulk_sqlite_inserter& operator*() { return *this; }
        constexpr bulk_sqlite_inserter& operator=(const T& value) {
            static auto sqlite_insert = impl::get_insert_statement<T>(store->table_name);
            const auto& [...members] = impl::get_cols<impl::db_col_type::ALL, T>(value);
            inserter.execute(sqlite_insert, members...);
            return *this;
        }

        template <bool throw_on_error=true>
        [[nodiscard]] std::conditional_t<throw_on_error, void, std::optional<std::string>> finalize() {
            if (auto res = inserter.finalize(); res.has_value()) {
                if constexpr (throw_on_error)
                    throw std::runtime_error(res.value());
                else
                    return res;
            }
            closed = true;
            return std::nullopt;
        }

        ~bulk_sqlite_inserter() {
            if (closed) return;
            std::ignore = finalize<false>(); // Hope for the best :(
        }

    private:
        sqlite_store<T>* store;
        impl::bulk_statement inserter;
        bool closed = false;
    };
}
