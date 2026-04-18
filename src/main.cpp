#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <cstdlib>
#include <vector>

#include "package_json.h"
#include "extension_js.h"
#include "platforms.h"

namespace fs = std::filesystem;

/* ========================= UTIL ========================= */

static std::optional<std::string> getenv_str(const char* key) {
    if (const char* v = std::getenv(key)) {
        if (*v) return std::string(v);
    }
    return std::nullopt;
}

static std::string home_dir() {
    if (IsWindows()) {
        if (auto v = getenv_str("USERPROFILE")) return *v;
        if (auto d = getenv_str("HOMEDRIVE")) {
            if (auto p = getenv_str("HOMEPATH")) return *d + "/" + *p;
        }
    } else if (IsXnu() || IsLinux()) {
        if (auto v = getenv_str("HOME")) return *v;
    }
    return {};
}

static std::optional<std::string> read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return std::nullopt;

    std::string s;
    f.seekg(0, std::ios::end);
    s.resize((size_t)f.tellg());
    f.seekg(0, std::ios::beg);
    f.read(s.data(), (std::streamsize)s.size());
    return s;
}

static void write_file(const fs::path& p, const unsigned char* data, size_t size) {
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data), size);
}

/* ========================= PARSE PACKAGE ========================= */

static rapidjson::Document parse_package() {
    rapidjson::Document doc;
    doc.Parse(reinterpret_cast<const char*>(package_json), package_json_len);

    if (doc.HasParseError() || !doc.IsObject()) {
        throw std::runtime_error("Invalid embedded package.json");
    }

    return doc;
}

static std::string get_required(const rapidjson::Document& doc, const char* key) {
    if (!doc.HasMember(key) || !doc[key].IsString()) {
        throw std::runtime_error(std::string("Missing field: ") + key);
    }
    return doc[key].GetString();
}

/* ========================= PATHS ========================= */

static std::string to_windows_path(const fs::path& p) {
    std::string s = p.string();

    if (!IsWindows())
        return s;

    // Normalize to forward slashes first
    for (auto& c : s) {
        if (c == '\\') c = '/';
    }

    // Handle Cosmopolitan-style /C/... → C:/...
    if (s.size() >= 3 && s[0] == '/' && std::isalpha(s[1]) && s[2] == '/') {
        char drive = s[1];
        s = std::string(1, drive) + ":" + s.substr(2);
    }

    // Handle broken \C\... → C:\...
    if (s.size() >= 3 && s[0] == '\\' && std::isalpha(s[1]) && s[2] == '\\') {
        char drive = s[1];
        s = std::string(1, drive) + ":" + s.substr(2);
    }

    // Convert to Windows slashes
    for (auto& c : s) {
        if (c == '/') c = '\\';
    }

    return s;
}

static std::vector<fs::path> extensions_root_variants() {
    std::string home = home_dir();
    if (home.empty()) return {};

    std::vector<fs::path> paths;
    paths.push_back(fs::path(home) / ".vscode/extensions");
    if (IsLinux()) {
        paths.push_back(fs::path(home) / ".var/app/com.visualstudio.code/data/vscode/extensions");
    }

    return paths;
}

static std::string make_dir_name(const rapidjson::Document& pkg) {
    return get_required(pkg, "publisher") + "." +
           get_required(pkg, "name") + "-" +
           get_required(pkg, "version");
}

static std::string make_id(const rapidjson::Document& pkg) {
    return get_required(pkg, "publisher") + "." +
           get_required(pkg, "name");
}

/* ========================= EXTENSIONS.JSON ========================= */

static rapidjson::Document load_extensions_json(const fs::path& p) {
    rapidjson::Document doc;

    if (!fs::exists(p)) {
        doc.SetArray();
        return doc;
    }

    auto txt = read_file(p);
    if (!txt) {
        doc.SetArray();
        return doc;
    }

    doc.Parse(txt->c_str());

    if (!doc.IsArray()) {
        doc.SetArray();
    }

    return doc;
}

static bool extension_exists(const rapidjson::Document& doc,
                             const std::string& id) {
    for (const auto& v : doc.GetArray()) {
        if (!v.IsObject()) continue;

        if (v.HasMember("identifier") &&
            v["identifier"].IsObject() &&
            v["identifier"].HasMember("id") &&
            v["identifier"]["id"].IsString()) {

            if (id == v["identifier"]["id"].GetString()) {
                return true;
            }
        }
    }
    return false;
}

static void append_extension(rapidjson::Document& doc,
                             const rapidjson::Document& pkg,
                             const fs::path& dir) {
    auto& alloc = doc.GetAllocator();

    rapidjson::Value entry(rapidjson::kObjectType);

    std::string id = make_id(pkg);
    std::string version = get_required(pkg, "version");

    // identifier
    rapidjson::Value identifier(rapidjson::kObjectType);
    identifier.AddMember(
        "id",
        rapidjson::Value(id.c_str(), alloc),
        alloc
    );

    entry.AddMember("identifier", identifier, alloc);

    // version
    entry.AddMember(
        "version",
        rapidjson::Value(version.c_str(), alloc),
        alloc
    );

    // relativeLocation
    std::string dir_name = make_dir_name(pkg);
    entry.AddMember(
        "relativeLocation",
        rapidjson::Value(dir_name.c_str(), alloc),
        alloc
    );

    // location
    auto winPath = to_windows_path(dir);
    rapidjson::Value location(rapidjson::kObjectType);
    location.AddMember(
        "path",
        rapidjson::Value(winPath.c_str(), alloc),
        alloc
    );
    location.AddMember("scheme", "file", alloc);

    entry.AddMember("location", location, alloc);

    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    entry.Accept(writer);
    std::cout << buffer.GetString() << std::endl;

    doc.PushBack(entry, alloc);
}

static void save_json(const fs::path& p, rapidjson::Document& doc) {
    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    doc.Accept(writer);

    std::ofstream f(p);
    f << buffer.GetString();
}

/* ========================= INSTALL ========================= */

int main() {
    try {
        auto pkg = parse_package();

        std::string id = make_id(pkg);
        std::string dirName = make_dir_name(pkg);

        std::vector<fs::path> paths = extensions_root_variants();
        for (const fs::path &root : paths) {
            if (root.empty() || !fs::exists(root))
                continue;

            fs::path target = root / dirName;
            fs::path extJsonPath = root / "extensions.json";

            if (!fs::exists(extJsonPath)) {
                std::cerr << "Failed to find extensions directory\n";
                return 1;
            }

            auto extJson = load_extensions_json(extJsonPath);

            if (extension_exists(extJson, id)) {
                std::cerr << "Extension already registered in extensions.json\n";
                return 1;
            }

            if (fs::exists(target)) {
                for (const auto& entry : fs::directory_iterator(target)) {
                    fs::remove_all(entry.path());
                }
            } else {
                fs::create_directories(target);
            }
            write_file(target / "package.json", package_json, package_json_len);
            write_file(target / "extension.js", extension_js, extension_js_len);

            append_extension(extJson, pkg, target);
            save_json(extJsonPath, extJson);

            std::cout << "Installed extension: " << id << "\n";
            std::cout << "Location: " << to_windows_path(target) << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}