// Defuse Together — SQLite wrapper.
//
// Minimal RAII handle around sqlite3*. Single connection guarded by an
// internal mutex; sufficient for the low write volume of session
// bookkeeping. If contention becomes a concern, switch to a per-thread
// connection pool — the public API does not assume a single connection.

#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace defuse::db {

class Statement;

class Database {
public:
    // Opens (or creates) the SQLite file and applies the schema from
    // `schema_sql_path`. Throws std::runtime_error on failure.
    Database(const std::filesystem::path& db_path,
             const std::filesystem::path& schema_sql_path);

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    ~Database();

    // Process-wide singleton, initialized by initInstance() and used by
    // the rest of the server.
    static Database& instance();
    static bool isInitialized() noexcept;
    static void initInstance(const std::filesystem::path& db_path,
                             const std::filesystem::path& schema_sql_path);

    // Execute a statement that does not return rows (INSERT/UPDATE/etc.).
    // Bindings are positional, by index 1..N.
    void execute(std::string_view sql,
                 const std::vector<std::string>& params = {});

    // Run a SELECT and invoke `row_cb` for each row. `row_cb` receives
    // the prepared Statement to read columns from.
    void query(std::string_view sql,
               const std::vector<std::string>& params,
               const std::function<void(Statement&)>& row_cb);

    // Convenience: first column of first row, if any.
    std::optional<std::string> queryScalar(std::string_view sql,
                                           const std::vector<std::string>& params = {});

    std::int64_t now() const;  // unix seconds

private:
    sqlite3* db_ = nullptr;
    std::mutex mu_;

    void applySchema(const std::filesystem::path& schema_sql_path);
};

// Thin reader exposed to row callbacks.
class Statement {
public:
    explicit Statement(sqlite3_stmt* stmt) : stmt_(stmt) {}

    std::string columnText(int index) const;
    std::int64_t columnInt(int index) const;
    bool columnIsNull(int index) const;

private:
    sqlite3_stmt* stmt_;
};

}  // namespace defuse::db
