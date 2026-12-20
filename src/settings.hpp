#pragma once
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include "vendor/picojson.h" // kazuho/picojson v1.3.0, BSD license in header
#ifdef _WIN32
#include <windows.h>
#endif

namespace settings {
namespace fs = std::filesystem;
using Limits = std::map<std::string, std::map<std::string, int>>;
using Json = picojson::value;
using Object = picojson::object;
enum class Result { loaded, missing, invalid, inaccessible };

inline bool parse(const std::string& data, Limits& defaults) {
    // The schema only permits ASCII keys, numbers and three levels of objects.
    int depth = 0;
    for (char c : data) {
        if (c == '[' || (c == '{' && ++depth > 3)) return false;
        if (c == '}' && --depth < 0) return false;
    }
    Json doc;
    std::string error;
    auto pos = picojson::parse(doc, data.begin(), data.end(), &error);
    if (!error.empty() || !doc.is<Object>()) return false;
    for (; pos != data.end(); ++pos)
        if (*pos != ' ' && *pos != '\n' && *pos != '\r' && *pos != '\t') return false;
    const auto& root = doc.get<Object>();
    if (root.size()!=2 || !doc.get("version").is<double>() ||
        (doc.get("version").get<double>() != 1 && doc.get("version").get<double>() != 2) || !doc.get("resources").is<Object>()) return false;
    const bool v2 = doc.get("version").get<double>() == 2;
    const auto& products = doc.get("resources").get<Object>();
    if (products.size()!=defaults.size()) return false;

    auto next = defaults;
    for (auto& [name, thresholds] : next) {
        auto it = products.find(name);
        if (it==products.end() || !it->second.is<Object>() ||
            it->second.get<Object>().size()!=(v2 ? 4u : 2u)) return false;
        if (v2) {
            for(const char* flag : {"enabled","favorite"}) {
                auto& value=it->second.get(flag);
                if(!value.is<bool>()) return false;
                thresholds[flag]=value.get<bool>();
            }
        }
        const auto& sale = it->second.get("sellAbove");
        const auto& buy = it->second.get("buyBelow");
        if (!sale.is<double>() || !buy.is<double>()) return false;
        const double s=sale.get<double>(), b=buy.get<double>();
        if (!(0<=b && b<=s && s<=500) || b!=int(b) || s!=int(s)) return false;
        thresholds["sale"]=int(s);
        thresholds["buy"]=int(b);
    }
    defaults.swap(next);
    return true;
}

inline std::string encode(const Limits& limits) {
    Object resources;
    for (const auto& [name, rule] : limits) {
        Object fields;
        fields["sellAbove"]=Json(double(rule.at("sale")));
        fields["buyBelow"]=Json(double(rule.at("buy")));
        fields["enabled"]=Json(bool(rule.at("enabled")));
        fields["favorite"]=Json(bool(rule.at("favorite")));
        resources[name]=Json(fields);
    }
    Object doc;
    doc["version"]=Json(2.0);
    doc["resources"]=Json(resources);
    return Json(doc).serialize(true);
}

class Repository {
    fs::path file;
    Limits previous;
    bool writable=false;
public:
    Result load(fs::path path, Limits& defaults) noexcept {
        writable=false;
        try {
            file=std::move(path);
            if (file.empty()) return Result::inaccessible;
            if (!fs::exists(file)) {
                writable=true;
                previous.clear();
                return Result::missing;
            }
            std::ifstream in(file, std::ios::binary|std::ios::ate);
            if (!in) return Result::inaccessible;
            const std::streamoff n=in.tellg();
            if (n<=0 || n>65536) return Result::invalid;
            std::string text(static_cast<size_t>(n),'\0');
            in.seekg(0);
            if (!in.read(text.data(), n)) return Result::inaccessible;
            if (!parse(text,defaults)) return Result::invalid;
            previous=defaults;
            writable=true;
            return Result::loaded;
        } catch (...) { return Result::inaccessible; }
    }

    enum class Write { saved, skipped, failed };
    Write save(const Limits& limits) noexcept {
        if (!writable || limits.empty() || limits==previous) return Write::skipped;
        try {
            auto tmp=file;
            tmp+=".tmp";
            const auto text=encode(limits);
            std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
            out<<text;
            out.close();
            if (!out) return Write::failed;
#ifdef _WIN32
            if (!MoveFileExW(tmp.c_str(), file.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return Write::failed;
#else
            fs::rename(tmp,file);
#endif
            previous=limits;
            return Write::saved;
        } catch (...) { return Write::failed; }
    }
};
}
