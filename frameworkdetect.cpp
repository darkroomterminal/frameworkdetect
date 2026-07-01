// frameworkdetect.cpp - v1.2
// A lightweight CLI tool that scans a local project directory and reports
// which frameworks / libraries it appears to use, based on config-file and
// keyword heuristics.
//
// Build:
//   g++ -std=c++17 -O2 -o frameworkdetect frameworkdetect.cpp
//
// See README.md for full usage documentation.

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

static const char* VERSION = "1.2.0";

// ----------------------------------------------------------------------
// Colors
// ----------------------------------------------------------------------
namespace col {
    bool enabled = true;
    std::string c(const char* code) { return enabled ? std::string("\033[") + code + "m" : ""; }
    std::string reset()  { return c("0"); }
    std::string bold()   { return c("1"); }
    std::string dim()    { return c("2"); }
    std::string green()  { return c("32"); }
    std::string cyan()   { return c("36"); }
    std::string yellow() { return c("33"); }
    std::string red()    { return c("31"); }
}

// ----------------------------------------------------------------------
// Help / Version
// ----------------------------------------------------------------------
void printHelp() {
    std::cout << col::bold() << "frameworkdetect v" << VERSION << col::reset() << "\n";
    std::cout << "Scan a project directory and detect the frameworks/libraries it uses.\n\n";
    std::cout << "Usage: frameworkdetect <path> [OPTIONS]\n\nOptions:\n";
    std::cout << "  -h, --help                 Show this help\n";
    std::cout << "      --version              Show version and exit\n";
    std::cout << "      --all                  Show all matches, not just the top ones\n";
    std::cout << "      --no-color             Disable colored output\n";
    std::cout << "  -d, --depth <N>            Max directory depth to scan (default: 6)\n";
    std::cout << "  -c, --category <cat>       Filter results by category (e.g. Backend, Frontend)\n";
    std::cout << "      --list-categories      List all known categories and exit\n";
    std::cout << "      --list-frameworks      List all known frameworks and exit\n";
    std::cout << "      --min-score <N>        Only show detections with score >= N\n";
    std::cout << "      --min-confidence <N>   Only show detections with confidence >= N%\n";
    std::cout << "      --exclude <dirs>       Comma-separated directory names to skip\n";
    std::cout << "                             (default: .git,node_modules,vendor,dist,build,target,.venv)\n";
    std::cout << "      --json                 Output results as JSON\n";
    std::cout << "  -o, --output <file>        Write output to a file instead of stdout\n";
    std::cout << "  -v, --verbose              Show evidence for each detection\n";
    std::cout << "  -q, --quiet                Suppress all output except results/errors\n";
    std::cout << "      --timeout <sec>        Network timeout in seconds (reserved for URL scans)\n";
    std::cout << "      --user-agent <ua>      Custom User-Agent (reserved for URL scans)\n";
    std::cout << "\nExamples:\n";
    std::cout << "  frameworkdetect .\n";
    std::cout << "  frameworkdetect ./my-app --json -o report.json\n";
    std::cout << "  frameworkdetect ./my-app -c Backend --min-confidence 60 -v\n";
}

void printVersion() {
    std::cout << "frameworkdetect v" << VERSION << "\n";
}

// ----------------------------------------------------------------------
// Rules
// ----------------------------------------------------------------------
struct Rule {
    std::string framework;
    std::string category;
    std::string configFile;      // exact filename, or glob like "*.uproject"
    std::vector<std::string> keywords; // substrings to search for inside the file (case-insensitive)
    int weight;                  // base weight if configFile matches
};

static const std::vector<Rule>& rules() {
    static const std::vector<Rule> R = {
        // === JavaScript / TypeScript ===
        {"React",      "Frontend", "package.json", {"\"react\""}, 5},
        {"Next.js",    "Frontend", "package.json", {"\"next\""}, 6},
        {"Vue.js",     "Frontend", "package.json", {"\"vue\""}, 5},
        {"Nuxt.js",    "Frontend", "package.json", {"\"nuxt\""}, 6},
        {"Angular",    "Frontend", "package.json", {"\"@angular/core\""}, 6},
        {"Vite",       "Frontend", "package.json", {"\"vite\""}, 6},
        {"SvelteKit",  "Frontend", "package.json", {"\"@sveltejs/kit\""}, 6},
        {"Express",    "Backend",  "package.json", {"\"express\""}, 5},
        {"NestJS",     "Backend",  "package.json", {"\"@nestjs/core\""}, 6},
        {"Bun",        "Runtime",  "package.json", {"\"bun\""}, 5},
        {"Jest",       "Testing",  "package.json", {"\"jest\""}, 4},
        {"Electron",   "Desktop",  "package.json", {"\"electron\""}, 5},

        // === Python ===
        {"Django",     "Backend", "requirements.txt", {"django"}, 5},
        {"Flask",      "Backend", "requirements.txt", {"flask"}, 5},
        {"FastAPI",    "Backend", "requirements.txt", {"fastapi"}, 6},
        {"PyTorch",    "ML",      "requirements.txt", {"torch"}, 5},
        {"TensorFlow", "ML",      "requirements.txt", {"tensorflow"}, 5},
        {"Streamlit",  "Frontend","requirements.txt", {"streamlit"}, 5},
        {"pytest",     "Testing", "requirements.txt", {"pytest"}, 4},

        // === Go ===
        {"Gin",   "Backend", "go.mod", {"gin-gonic/gin"}, 6},
        {"Echo",  "Backend", "go.mod", {"labstack/echo"}, 6},
        {"Fiber", "Backend", "go.mod", {"gofiber/fiber"}, 6},
        {"Chi",   "Backend", "go.mod", {"go-chi/chi"}, 5},

        // === Rust ===
        {"Actix Web", "Backend", "Cargo.toml", {"actix-web"}, 6},
        {"Rocket",    "Backend", "Cargo.toml", {"rocket"}, 6},
        {"Axum",      "Backend", "Cargo.toml", {"axum"}, 6},
        {"Bevy",      "Game",    "Cargo.toml", {"bevy"}, 6},
        {"Tauri",     "Desktop", "Cargo.toml", {"tauri"}, 6},

        // === C++ / Native ===
        {"Qt",            "C++ / Native", "CMakeLists.txt", {"qt", "qt6"}, 6},
        {"Boost",         "C++ / Native", "CMakeLists.txt", {"boost"}, 5},
        {"OpenCV",        "C++ / Native", "CMakeLists.txt", {"opencv"}, 5},
        {"Unreal Engine", "Game",         "*.uproject", {}, 7},
        {"CMake",         "Build System", "CMakeLists.txt", {}, 4},

        // === Java / JVM ===
        {"Spring Boot", "Backend", "pom.xml",       {"spring-boot"}, 7},
        {"Spring Boot", "Backend", "build.gradle",  {"spring-boot"}, 7},
        {"Maven",       "Build System", "pom.xml",  {}, 3},
        {"Gradle",      "Build System", "build.gradle", {}, 3},

        // === .NET ===
        {"ASP.NET Core", "Backend",  "*.csproj", {"Microsoft.AspNetCore"}, 6},
        {"Blazor",       "Frontend", "*.csproj", {"Blazor"}, 6},

        // === Others ===
        {"Laravel", "Backend", "composer.json", {"laravel"}, 7},
        {"Flutter", "Mobile",  "pubspec.yaml",  {"flutter"}, 6},
    };
    return R;
}

// ----------------------------------------------------------------------
// Detection result
// ----------------------------------------------------------------------
struct Detection {
    std::string framework;
    std::string category;
    int score = 0;
    int confidence = 0;
    std::vector<std::string> evidence;
};

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------
std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

// Very small glob matcher supporting a single leading "*" (e.g. "*.uproject")
bool matchesGlob(const std::string& pattern, const std::string& filename) {
    if (pattern.size() >= 1 && pattern[0] == '*') {
        std::string suffix = pattern.substr(1);
        if (filename.size() < suffix.size()) return false;
        return filename.compare(filename.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
    return pattern == filename;
}

std::vector<std::string> splitCsv(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

std::string readFileSafe(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return "";
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// ----------------------------------------------------------------------
// Scanner
// ----------------------------------------------------------------------
struct ScanOptions {
    int maxDepth = 6;
    std::unordered_set<std::string> excludeDirs = {
        ".git", "node_modules", "vendor", "dist", "build", "target", ".venv", "__pycache__"
    };
    bool verbose = false;
};

std::vector<Detection> scanDirectory(const fs::path& root, const ScanOptions& opts) {
    std::vector<Detection> results;
    if (!fs::exists(root) || !fs::is_directory(root)) {
        return results;
    }

    // Collect candidate files up to maxDepth, skipping excluded dirs.
    std::vector<fs::path> candidateFiles;

    std::function<void(const fs::path&, int)> walk = [&](const fs::path& dir, int depth) {
        if (depth > opts.maxDepth) return;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            const auto& p = entry.path();
            if (entry.is_directory()) {
                std::string name = p.filename().string();
                if (opts.excludeDirs.count(name)) continue;
                walk(p, depth + 1);
            } else if (entry.is_regular_file()) {
                candidateFiles.push_back(p);
            }
        }
    };
    walk(root, 0);

    for (const auto& rule : rules()) {
        for (const auto& file : candidateFiles) {
            std::string filename = file.filename().string();
            if (!matchesGlob(rule.configFile, filename)) continue;

            Detection d;
            d.framework = rule.framework;
            d.category  = rule.category;
            d.score     = rule.weight;
            d.evidence.push_back(filename + " found (" + fs::relative(file, root).string() + ")");

            if (!rule.keywords.empty()) {
                std::string content = toLower(readFileSafe(file));
                bool anyKeyword = false;
                for (const auto& kw : rule.keywords) {
                    if (content.find(toLower(kw)) != std::string::npos) {
                        anyKeyword = true;
                        d.evidence.push_back("keyword '" + kw + "' present in " + filename);
                        d.score += 3;
                    }
                }
                if (!anyKeyword) continue; // config file present but keyword absent -> skip
            }

            d.confidence = std::min(100, d.score * 10);
            results.push_back(d);
        }
    }

    // Merge duplicate framework entries (e.g. Spring Boot from pom.xml AND build.gradle)
    std::vector<Detection> merged;
    for (auto& d : results) {
        auto it = std::find_if(merged.begin(), merged.end(), [&](const Detection& m) {
            return m.framework == d.framework;
        });
        if (it == merged.end()) {
            merged.push_back(d);
        } else {
            it->score = std::max(it->score, d.score);
            it->confidence = std::min(100, it->score * 10);
            for (auto& e : d.evidence) it->evidence.push_back(e);
        }
    }

    std::sort(merged.begin(), merged.end(), [](const Detection& a, const Detection& b) {
        return a.score > b.score;
    });

    return merged;
}

// ----------------------------------------------------------------------
// Output
// ----------------------------------------------------------------------
std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

void printJson(std::ostream& os, const std::vector<Detection>& dets, const std::string& target, bool verbose) {
    os << "{\"target\":\"" << jsonEscape(target) << "\",\"detections\":[";
    for (size_t i = 0; i < dets.size(); ++i) {
        const auto& d = dets[i];
        os << "{\"framework\":\"" << jsonEscape(d.framework) << "\","
           << "\"category\":\"" << jsonEscape(d.category) << "\","
           << "\"score\":" << d.score << ","
           << "\"confidence\":" << d.confidence;
        if (verbose) {
            os << ",\"evidence\":[";
            for (size_t j = 0; j < d.evidence.size(); ++j) {
                os << "\"" << jsonEscape(d.evidence[j]) << "\"";
                if (j + 1 < d.evidence.size()) os << ",";
            }
            os << "]";
        }
        os << "}";
        if (i + 1 < dets.size()) os << ",";
    }
    os << "]}\n";
}

void printHuman(std::ostream& os, const std::vector<Detection>& dets, const std::string& target, bool verbose) {
    if (dets.empty()) {
        os << col::yellow() << "No frameworks detected in " << target << col::reset() << "\n";
        return;
    }
    os << col::green() << "Detected frameworks for " << target << ":" << col::reset() << "\n";
    for (const auto& d : dets) {
        os << "* " << col::bold() << d.framework << col::reset()
           << " [" << d.category << "] confidence=" << d.confidence << "% score=" << d.score << "\n";
        if (verbose) {
            for (const auto& e : d.evidence) {
                os << "    " << col::dim() << "- " << e << col::reset() << "\n";
            }
        }
    }
}

void listCategories() {
    std::unordered_set<std::string> cats;
    for (const auto& r : rules()) cats.insert(r.category);
    std::vector<std::string> sorted(cats.begin(), cats.end());
    std::sort(sorted.begin(), sorted.end());
    std::cout << col::bold() << "Known categories:" << col::reset() << "\n";
    for (const auto& c : sorted) std::cout << "  - " << c << "\n";
}

void listFrameworks() {
    std::vector<std::string> names;
    for (const auto& r : rules()) names.push_back(r.framework);
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    std::cout << col::bold() << "Known frameworks:" << col::reset() << "\n";
    for (const auto& n : names) std::cout << "  - " << n << "\n";
}

// ----------------------------------------------------------------------
// Main
// ----------------------------------------------------------------------
int main(int argc, char** argv) {
    if (argc < 2) {
        printHelp();
        return 1;
    }

    std::string first = argv[1];
    if (first == "-h" || first == "--help") { printHelp(); return 0; }
    if (first == "--version") { printVersion(); return 0; }
    if (first == "--list-categories") { listCategories(); return 0; }
    if (first == "--list-frameworks") { listFrameworks(); return 0; }

    std::string target = first;
    bool showAll = false, jsonOutput = false, verbose = false, quiet = false;
    std::string categoryFilter;
    std::string outputFile;
    int minScore = 0, minConfidence = 0;
    ScanOptions opts;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--all") showAll = true;
        else if (arg == "--json") jsonOutput = true;
        else if (arg == "--no-color") col::enabled = false;
        else if ((arg == "-c" || arg == "--category") && i + 1 < argc) categoryFilter = argv[++i];
        else if ((arg == "-d" || arg == "--depth") && i + 1 < argc) opts.maxDepth = std::stoi(argv[++i]);
        else if (arg == "--min-score" && i + 1 < argc) minScore = std::stoi(argv[++i]);
        else if (arg == "--min-confidence" && i + 1 < argc) minConfidence = std::stoi(argv[++i]);
        else if (arg == "--exclude" && i + 1 < argc) {
            for (auto& d : splitCsv(argv[++i])) opts.excludeDirs.insert(d);
        }
        else if ((arg == "-o" || arg == "--output") && i + 1 < argc) outputFile = argv[++i];
        else if (arg == "-v" || arg == "--verbose") verbose = true;
        else if (arg == "-q" || arg == "--quiet") quiet = true;
        else if (arg == "--timeout" && i + 1 < argc) { ++i; /* reserved for URL scans */ }
        else if (arg == "--user-agent" && i + 1 < argc) { ++i; /* reserved for URL scans */ }
        else if (arg == "-h" || arg == "--help") { printHelp(); return 0; }
        else {
            std::cerr << col::red() << "Unknown option: " << arg << col::reset() << "\n";
            return 1;
        }
    }

    if (!quiet && !jsonOutput) {
        std::cerr << col::dim() << "Scanning " << target << " (depth=" << opts.maxDepth << ")..." << col::reset() << "\n";
    }

    opts.verbose = verbose;
    auto start = Clock::now();
    std::vector<Detection> results = scanDirectory(target, opts);
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();

    // Filters
    std::vector<Detection> filtered;
    for (auto& d : results) {
        if (!categoryFilter.empty() && toLower(d.category) != toLower(categoryFilter)) continue;
        if (d.score < minScore) continue;
        if (d.confidence < minConfidence) continue;
        filtered.push_back(d);
    }
    if (!showAll && filtered.size() > 10) {
        filtered.resize(10);
    }

    std::ostringstream buffer;
    if (jsonOutput) {
        printJson(buffer, filtered, target, verbose);
    } else {
        printHuman(buffer, filtered, target, verbose);
        if (!quiet) {
            buffer << col::dim() << "(" << results.size() << " total match(es), scanned in "
                   << elapsedMs << "ms)" << col::reset() << "\n";
        }
    }

    if (!outputFile.empty()) {
        std::ofstream out(outputFile);
        if (!out) {
            std::cerr << col::red() << "Failed to write to " << outputFile << col::reset() << "\n";
            return 1;
        }
        out << buffer.str();
        if (!quiet) std::cout << "Report written to " << outputFile << "\n";
    } else {
        std::cout << buffer.str();
    }

    return 0;
}