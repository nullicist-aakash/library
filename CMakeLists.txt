cmake_minimum_required(VERSION 4.2)
project(library)

set(CMAKE_CXX_STANDARD 26)

add_executable(library main.cpp
    io/include.h
    io/csv/fast-csv-cpp-parser.h
    io/csv/csv.h
    utils/parser.h
    utils/parser.cpp
    utils/concepts.h
    utils/include.h
    utils/format.h
    io/mmap_vector.h
    io/sql/impl.h
    utils/enums.h
    utils/reflection.h
    io/sql/sqlite.h
    io/sql/include.h
    utils/floating.h
    io/sql/test.cpp
    io/cache_node/include.h
    io/cache_node/identity.h
    io/cache_node/memory_cache.h
    io/cache_node/utils.h
    io/cache_node/disk_cache.h
    io/cache_node/sql_cache.h
    utils/strings.h
    utils/expression_tree.h
    utils/expression_tree.cpp
    io/json.h
)

target_compile_options(library PRIVATE
    -freflection
    # -fanalyzer
    -Wno-mismatched-new-delete

    # ===== Warnings: Make the compiler angry =====
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wsign-conversion
    -Wshadow
    -Wshadow=local
    -Wnon-virtual-dtor
    -Wold-style-cast
    -Wcast-align
    -Wcast-qual
    -Woverloaded-virtual
    -Wnull-dereference
    -Wdouble-promotion
    -Wformat=2
    -Wimplicit-fallthrough
    -Wduplicated-cond
    -Wduplicated-branches
    -Wlogical-op
    -Wuseless-cast
    -Wmisleading-indentation
    -Wzero-as-null-pointer-constant
    -Wundef
    -Wredundant-decls
    -Wfloat-equal
    -Wswitch-enum
    -Wswitch-default
    -Wmissing-declarations
    -Wmissing-include-dirs
    -Winvalid-pch
    -Wstrict-aliasing=2

    # Make warnings fatal
    -Werror

    # ===== Sanitizers (runtime murder mode) =====
    -fsanitize=address
    -fsanitize=undefined
    -fsanitize=leak
    -fsanitize=pointer-compare
    -fsanitize=pointer-subtract
    -fsanitize=alignment
    -fsanitize=bounds
    -fsanitize=enum
    -fsanitize=return
    -fsanitize=shift
    -fsanitize=signed-integer-overflow
    -fsanitize=vptr

    # ===== Debugging =====
    -fno-omit-frame-pointer
    -fno-optimize-sibling-calls
    -g3
    -O0

    # ===== Extra paranoia =====
    -fstack-protector-strong
    -D_GLIBCXX_ASSERTIONS
    -D_FORTIFY_SOURCE=3
)

target_link_options(library PRIVATE
    -Wl,--export-dynamic,-rpath,/usr/local/gcc-master/lib64
    -fsanitize=address
    -fsanitize=undefined
    -fsanitize=leak
)

find_package(fmt CONFIG REQUIRED)
find_package(CURL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

target_link_libraries(library PRIVATE
    fmt::fmt
    nlohmann_json::nlohmann_json
    CURL::libcurl
    SQLite::SQLite3
    spdlog::spdlog
)
