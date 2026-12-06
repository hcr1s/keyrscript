#include "source.hpp"
#include "desktop.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>

namespace senda {
namespace {
constexpr size_t maxFileBytes = 16 * 1024 * 1024;
constexpr size_t maxTotalBytes = 64 * 1024 * 1024;

void setSource(std::vector<Statement>& statements, const std::string& path) {
    for (auto& statement : statements) {
        statement.source = path;
        setSource(statement.body, path);
        setSource(statement.otherwise, path);
        setSource(statement.finalizer, path);
    }
}

class Loader {
    struct Identity {
        ULONGLONG volume;
        std::array<BYTE, 16> file;
        bool operator==(const Identity&) const = default;
    };
    std::vector<Identity> active;
    std::vector<Identity> loaded;
    size_t totalBytes = 0;
    size_t fileCount = 0;

    [[noreturn]] void fail(const std::string& message, const std::filesystem::path& path, const Statement* origin) const {
        throw Error(origin ? origin->line : 1, message, origin ? origin->source : utf8(path.wstring()));
    }

    Identity identify(const std::filesystem::path& path, const Statement* origin) const {
        HANDLE file = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr, OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE) fail("Cannot identify source file '" + utf8(path.wstring()) + "'.", path, origin);
        FILE_ID_INFO info{};
        BOOL success = GetFileInformationByHandleEx(file, FileIdInfo, &info, sizeof(info));
        CloseHandle(file);
        if (!success) fail("Cannot identify source file '" + utf8(path.wstring()) + "'.", path, origin);
        Identity identity{info.VolumeSerialNumber, {}};
        std::memcpy(identity.file.data(), info.FileId.Identifier, identity.file.size());
        return identity;
    }

    std::string read(const std::filesystem::path& path, const Statement* origin) {
        std::ifstream file(path, std::ios::binary);
        if (!file) fail("Cannot open source file '" + utf8(path.wstring()) + "'.", path, origin);
        std::string source;
        char buffer[8192];
        while (file.read(buffer, sizeof(buffer)) || file.gcount()) {
            auto count = static_cast<size_t>(file.gcount());
            if (count > maxFileBytes - source.size()) fail("Source file exceeds 16 MiB.", path, origin);
            if (count > maxTotalBytes - totalBytes) fail("Combined source exceeds 64 MiB.", path, origin);
            source.append(buffer, count);
            totalBytes += count;
        }
        if (!file.eof() || file.bad()) fail("Cannot read source file '" + utf8(path.wstring()) + "'.", path, origin);
        try { wide(source); }
        catch (const std::exception& error) { throw Error(1, error.what(), utf8(path.wstring())); }
        return source;
    }

public:
    std::vector<Statement> load(const std::filesystem::path& requested, const Statement* origin = nullptr) {
        std::error_code error;
        auto path = std::filesystem::canonical(requested, error);
        if (error) fail("Cannot resolve source file '" + utf8(requested.wstring()) + "'.", requested, origin);
        if (!std::filesystem::is_regular_file(path, error) || error)
            fail("Source is not a regular file: '" + utf8(path.wstring()) + "'.", path, origin);
        auto identity = identify(path, origin);
        if (std::find(active.begin(), active.end(), identity) != active.end())
            fail("Include cycle reaches '" + utf8(path.wstring()) + "'.", path, origin);
        if (std::find(loaded.begin(), loaded.end(), identity) != loaded.end()) return {};
        if (active.size() >= 32) fail("Source includes cannot exceed 32 active files.", path, origin);
        if (fileCount >= 256) fail("A script cannot load more than 256 source files.", path, origin);
        ++fileCount;
        active.push_back(identity);
        struct PopActive {
            std::vector<Identity>& paths;
            ~PopActive() { paths.pop_back(); }
        } cleanup{active};

        auto source = read(path, origin);
        std::vector<Statement> statements;
        const auto sourceName = utf8(path.wstring());
        try { statements = parse(source, false); }
        catch (const Error& error) {
            if (!error.source.empty()) throw;
            throw Error(error.line, error.detail, sourceName);
        }
        setSource(statements, sourceName);
        std::vector<Statement> result;
        for (auto& statement : statements) {
            if (statement.command == "include") {
                auto included = load(path.parent_path() / std::filesystem::path(wide(statement.arguments[0])), &statement);
                result.insert(result.end(), std::make_move_iterator(included.begin()), std::make_move_iterator(included.end()));
            } else result.push_back(std::move(statement));
        }
        loaded.push_back(identity);
        return result;
    }
};
}

std::vector<Statement> loadScript(const std::filesystem::path& path) {
    auto statements = Loader{}.load(path);
    validateFunctions(statements);
    return statements;
}
}
