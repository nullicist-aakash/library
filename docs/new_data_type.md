# Places to add new data type
## SQL

- `io/sql/impl.h`:
  - Add new data type in `db_data_type`, this will be shared with all SQLITE implementations.
  - Add the support in `get_db_data_type`, as it is used to convert C++ type to above enum type.
  - Add the support in `serialize`, as it is used to convert the C++ type to common SQL representation. This representation will be used by all SQL implementations.
- `io/sql/sqlite.h`:
  - Add handling in `deserialize` to convert from SQLite representation to C++ representation.
  - Add handling in `serialize` to convert from common SQL representation to SQLite representation.
  - Add handling in `get_db_data_type_to_store` to restrict from common SQL types to SQLite specific types.
  - Add handling in `db_expr_node` to handle support for predicate.
  - Add handling in `value_extractor::operator()` to convert from predicate types to common SQL representation.
- `io/sql/test.cpp`:
  - Add unit test.
- `utils/expression_tree.h`:
  - Add data type in `data_type`.
  - Add handling in `get_data_type` to convert C++ type to enum.
  - Add handling in `expr_predicate`, in case some custom value needs to be returned.
