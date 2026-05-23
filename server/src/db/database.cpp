#include "database.h"

#include <chrono>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace defuse::db {

namespace {

std::unique_ptr<Database> g_instance;

[[noreturn]] void throwSqlite(sqlite3* db, std::string_view what) {
    std::ostringstream os;
    os << "sqlite: " << what << " — " << (db ? sqlite3_errmsg(db) : "no db handle");
    throw std::runtime_error(os.str());
}

std::string slurp(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path.string());
    std::ostringstream os;
    os << in.rdbuf();
    return os.str();
}

}  // namespace

Database::Database(const std::filesystem::path& db_path,
                   const std::filesystem::path& schema_sql_path) {
    if (sqlite3_open(db_path.string().c_str(), &db_) != SQLITE_OK) {
        throwSqlite(db_, "open " + db_path.string());
    }
    sqlite3_busy_timeout(db_, 2000);
    applySchema(schema_sql_path);
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

Database& Database::instance() {
    if (!g_instance) {
        throw std::logic_error("Database::instance() before initInstance()");
    }
    return *g_instance;
}

bool Database::isInitialized() noexcept {
    return g_instance != nullptr;
}

void Database::initInstance(const std::filesystem::path& db_path,
                            const std::filesystem::path& schema_sql_path) {
    g_instance = std::make_unique<Database>(db_path, schema_sql_path);
}

void Database::applySchema(const std::filesystem::path& schema_sql_path) {
    const auto sql = slurp(schema_sql_path);
    char* err = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        const std::string msg = err ? err : "schema exec failed";
        sqlite3_free(err);
        throw std::runtime_error("sqlite schema: " + msg);
    }
}

void Database::execute(std::string_view sql, const std::vector<std::string>& params) {
    std::lock_guard lock(mu_);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.data(), static_cast<int>(sql.size()),
                           &stmt, nullptr) != SQLITE_OK) {
        throwSqlite(db_, "prepare");
    }
    for (std::size_t i = 0; i < params.size(); ++i) {
        sqlite3_bind_text(stmt, static_cast<int>(i + 1),
                          params[i].c_str(), -1, SQLITE_TRANSIENT);
    }
    const int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        throwSqlite(db_, "step");
    }
}

void Database::query(std::string_view sql,
                     const std::vector<std::string>& params,
                     const std::function<void(Statement&)>& row_cb) {
    std::lock_guard lock(mu_);
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(db_, sql.data(), static_cast<int>(sql.size()),
                           &raw, nullptr) != SQLITE_OK) {
        throwSqlite(db_, "prepare");
    }
    for (std::size_t i = 0; i < params.size(); ++i) {
        sqlite3_bind_text(raw, static_cast<int>(i + 1),
                          params[i].c_str(), -1, SQLITE_TRANSIENT);
    }
    Statement stmt(raw);
    int rc;
    while ((rc = sqlite3_step(raw)) == SQLITE_ROW) {
        row_cb(stmt);
    }
    sqlite3_finalize(raw);
    if (rc != SQLITE_DONE) {
        throwSqlite(db_, "step (query)");
    }
}

std::optional<std::string> Database::queryScalar(std::string_view sql,
                                                 const std::vector<std::string>& params) {
    std::optional<std::string> out;
    query(sql, params, [&](Statement& s) {
        if (!out) out = s.columnText(0);
    });
    return out;
}

std::int64_t Database::now() const {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

// --- Statement ----------------------------------------------------------

std::string Statement::columnText(int index) const {
    const auto* p = sqlite3_column_text(stmt_, index);
    if (!p) return {};
    return std::string(reinterpret_cast<const char*>(p),
                       static_cast<std::size_t>(sqlite3_column_bytes(stmt_, index)));
}

std::int64_t Statement::columnInt(int index) const {
    return sqlite3_column_int64(stmt_, index);
}

bool Statement::columnIsNull(int index) const {
    return sqlite3_column_type(stmt_, index) == SQLITE_NULL;
}

}  // namespace defuse::db
