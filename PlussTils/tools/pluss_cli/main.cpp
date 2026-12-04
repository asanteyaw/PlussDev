// The `pluss` command: run a single C++ file against this PlussII, start a project, check the setup.
//
//   pluss run hello.cpp [more.cpp ...] [-- program arguments]
//   pluss new myproject
//   pluss doctor
//
// It lives in the bin folder of the extracted download and finds everything else from there, so it
// works wherever the download was unpacked. It needs only CMake and a C++20 compiler, which the
// download needs anyway; it adds no library of its own.

#include <pluss/version.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <functional>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <atomic>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace {

// ---- running other programs ---------------------------------------------------------------------

// A file name for one captured run: programs run at the same time (pluss run --parallel) must not share one.
std::string capture_name(unsigned long process) {
  static std::atomic<unsigned> next{0};
  return "pluss_cli_" + std::to_string(process) + "_" + std::to_string(next++) + ".log";
}

struct Outcome {
  int code{-1};
  std::string output;  // what the program printed, when it was captured
};

#if defined(_WIN32)

[[nodiscard]] std::wstring wide(const std::string& text) {
  if (text.empty()) return {};
  const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring out(static_cast<std::size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
  return out;
}

// One argument quoted so that CommandLineToArgvW gives it back unchanged.
[[nodiscard]] std::wstring quoted(const std::wstring& arg) {
  if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) return arg;
  std::wstring out = L"\"";
  for (std::size_t i = 0; i < arg.size(); ++i) {
    std::size_t slashes = 0;
    while (i < arg.size() && arg[i] == L'\\') {
      ++slashes;
      ++i;
    }
    if (i == arg.size()) {
      out.append(slashes * 2, L'\\');
      break;
    }
    if (arg[i] == L'"') {
      out.append(slashes * 2 + 1, L'\\');
      out += L'"';
    } else {
      out.append(slashes, L'\\');
      out += arg[i];
    }
  }
  out += L'"';
  return out;
}

Outcome run_program(const std::vector<std::string>& args, bool capture) {
  Outcome outcome;
  std::wstring command;
  for (const auto& arg : args) command += (command.empty() ? L"" : L" ") + quoted(wide(arg));

  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  HANDLE log = INVALID_HANDLE_VALUE;
  fs::path log_path;
  if (capture) {
    log_path = fs::temp_directory_path() / capture_name(GetCurrentProcessId());
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    log = CreateFileW(log_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    startup.dwFlags |= STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = log;
    startup.hStdError = log;
  }
  if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, capture, 0, nullptr, nullptr, &startup, &process)) {
    outcome.output = "could not start '" + args.front() + "'";
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
    return outcome;
  }
  WaitForSingleObject(process.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(process.hProcess, &code);
  CloseHandle(process.hProcess);
  CloseHandle(process.hThread);
  if (log != INVALID_HANDLE_VALUE) {
    CloseHandle(log);
    std::ifstream in(log_path, std::ios::binary);
    outcome.output.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    std::error_code ignored;
    fs::remove(log_path, ignored);
  }
  outcome.code = static_cast<int>(code);
  return outcome;
}

#else

Outcome run_program(const std::vector<std::string>& args, bool capture) {
  Outcome outcome;
  std::vector<char*> argv;
  for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
  argv.push_back(nullptr);

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  fs::path log_path;
  if (capture) {
    log_path = fs::temp_directory_path() / capture_name(static_cast<unsigned long>(getpid()));
    posix_spawn_file_actions_addopen(&actions, 1, log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    posix_spawn_file_actions_adddup2(&actions, 1, 2);
  }
  pid_t pid = 0;
  const int started = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  if (started != 0) {
    outcome.output = "could not start '" + args.front() + "'";
    return outcome;
  }
  int status = 0;
  waitpid(pid, &status, 0);
  outcome.code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
  if (capture) {
    std::ifstream in(log_path, std::ios::binary);
    outcome.output.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    std::error_code ignored;
    fs::remove(log_path, ignored);
  }
  return outcome;
}

#endif

// ---- where things are ----------------------------------------------------------------------------

[[nodiscard]] fs::path self_path() {
#if defined(_WIN32)
  std::wstring buffer(32768, L'\0');
  const DWORD size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  buffer.resize(size);
  return fs::path(buffer);
#elif defined(__APPLE__)
  std::uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string buffer(size, '\0');
  if (_NSGetExecutablePath(buffer.data(), &size) != 0) return {};
  return fs::weakly_canonical(fs::path(buffer.c_str()));
#else
  std::error_code ec;
  return fs::read_symlink("/proc/self/exe", ec);
#endif
}

// The extracted download this program came from: <prefix>/bin/pluss.
[[nodiscard]] fs::path sdk_prefix() {
  const fs::path self = self_path();
  if (self.empty()) return {};
  const fs::path prefix = self.parent_path().parent_path();
  return fs::exists(prefix / "include" / "pluss" / "pluss.h") ? prefix : fs::path{};
}

[[nodiscard]] fs::path cache_root() {
#if defined(_WIN32)
  if (const char* base = std::getenv("LOCALAPPDATA")) return fs::path(base) / "pluss" / "cache";
#elif defined(__APPLE__)
  if (const char* home = std::getenv("HOME")) return fs::path(home) / "Library" / "Caches" / "pluss";
#else
  if (const char* base = std::getenv("XDG_CACHE_HOME"); base != nullptr && *base != '\0') return fs::path(base) / "pluss";
  if (const char* home = std::getenv("HOME")) return fs::path(home) / ".cache" / "pluss";
#endif
  return fs::temp_directory_path() / "pluss";
}

[[nodiscard]] std::string slashes(const fs::path& path) {
  std::string text = path.generic_string();
  return text;
}

[[nodiscard]] std::string hash_hex(std::string_view text) {
  std::uint64_t h = 0xcbf29ce484222325ULL;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 0x100000001b3ULL;
  }
  constexpr std::string_view digits = "0123456789abcdef";
  std::string out;
  for (int shift = 60; shift >= 0; shift -= 4) out += digits[(h >> shift) & 0xF];
  return out;
}

[[nodiscard]] std::string read_text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Write a file only if its text changed, so an unchanged project is not reconfigured.
bool write_if_changed(const fs::path& path, const std::string& text) {
  if (fs::exists(path) && read_text(path) == text) return false;
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
  return true;
}

[[nodiscard]] std::vector<std::string> extra_cmake_args() {
  std::vector<std::string> out;
  if (const char* raw = std::getenv("PLUSS_CMAKE_ARGS")) {
    std::istringstream in(raw);
    std::string word;
    while (in >> word) out.push_back(word);
  }
  return out;
}

// What CMake needs to find this download and, on Windows, to use the toolset the download is built with.
[[nodiscard]] std::vector<std::string> configure_args(const fs::path& source, const fs::path& build, const fs::path& prefix, const std::string& type) {
  std::vector<std::string> args{"cmake", "-S", slashes(source), "-B", slashes(build), "-DCMAKE_PREFIX_PATH=" + slashes(prefix),
                                "-DCMAKE_BUILD_TYPE=" + type};
#if defined(_WIN32)
  args.insert(args.end(), {"-G", "Visual Studio 17 2022", "-T", "ClangCL"});
#endif
  for (auto& extra : extra_cmake_args()) args.push_back(std::move(extra));
  return args;
}

// ---- commands -----------------------------------------------------------------------------------

void usage() {
  std::cout << "pluss " << PLUSS_VERSION_STRING << " (" << PLUSS_RELEASE_CHANNEL << ")\n\n"
            << "  pluss run program.cpp [more.cpp ...] [-- args]     build each program (a file with main) and run it; the\n"
            << "                                                     .cpp beside each local header it includes is built in\n"
            << "      --release | --debug     build type (default: RelWithDebInfo)\n"
            << "      --verbose               show the build output\n"
            << "      --clean                 discard the cached build first\n"
            << "      --report[=page.html]    also write one page of everything it printed and showed (tables, plots)\n"
            << "      --parallel              run the programs at the same time (outputs printed whole, in order)\n"
            << "  pluss check file.cpp [--json]                      build without running; list errors (- reads stdin)\n"
            << "  pluss new name                                     start a project in a new folder\n"
            << "  pluss kernel install [options]                     add the PlussII C++ kernel to Jupyter and VS Code\n"
            << "  pluss kernel install name                          another kernel beside the others, named (and shown as) name\n"
            << "  pluss kernel check [--fix] [notebook ...]          check the kernel and VS Code, and the notebooks named\n"
            << "  pluss kernel list                                  the installed kernels: name and path\n"
            << "  pluss kernel rename old new                        give a kernel another name\n"
            << "  pluss kernel remove name [name ...]                unregister kernels and delete their libraries\n"
            << "  pluss kernel clean [--yes]                         remove kernels whose download is gone, after asking\n"
            << "  pluss kernel purge [--yes]                         remove every PlussII kernel, after asking\n"
            << "  pluss doctor                                       check that this machine can build\n"
            << "  pluss version                                      print the version\n\n"
            << "Set PLUSS_CMAKE_ARGS to add arguments to the CMake configure step.\n";
}

bool is_source(std::string_view arg) {
  const auto dot = arg.rfind('.');
  if (dot == std::string_view::npos) return false;
  std::string ext(arg.substr(dot));
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return ext == ".cpp" || ext == ".cc" || ext == ".cxx";
}

// ---- run: one shared project per download, so every program reuses one precompiled header -------

[[nodiscard]] std::optional<fs::path> built_program(const fs::path& dir, const std::string& stem) {
  for (const fs::path& candidate : {dir / stem, dir / (stem + ".exe")}) {
    if (fs::is_regular_file(candidate)) return candidate;
  }
  return std::nullopt;
}

// Only one `pluss run` at a time may change the shared project; the others wait their turn.
class WorkLock {
 public:
  explicit WorkLock(const fs::path& work) : path_(work / "lock") {
    std::error_code ec;
    fs::create_directories(work, ec);
    for (int attempt = 0; attempt < 1200; ++attempt) {  // up to a minute, then assume a crashed run left it
      if (fs::create_directory(path_, ec)) {
        held_ = true;
        return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    held_ = true;
  }
  ~WorkLock() {
    if (held_) {
      std::error_code ec;
      fs::remove(path_, ec);
    }
  }
  WorkLock(const WorkLock&) = delete;
  WorkLock& operator=(const WorkLock&) = delete;

 private:
  fs::path path_;
  bool held_{false};
};

struct Program {
  std::string id;  // a hash of its source files
  std::string stem;
  std::vector<fs::path> sources;
};

// The project's include/ folder for a program: the one in the program's own folder, or in the nearest folder above it
// that has one (the usual project layout keeps include/ at the top and programs in src/ folders below it).
std::optional<fs::path> project_include(const fs::path& main_file) {
  static const std::vector<fs::path> system_dirs{"/usr/include", "/usr/local/include", "/opt/homebrew/include", "/opt/include"};
  fs::path dir = main_file.parent_path();
  for (int up = 0; up < 8; ++up) {
    const fs::path include = dir / "include";
    if (fs::is_directory(include) && std::find(system_dirs.begin(), system_dirs.end(), include) == system_dirs.end()) return include;
    if (!dir.has_parent_path() || dir == dir.parent_path()) break;
    dir = dir.parent_path();
  }
  return std::nullopt;
}

// Where a program's own headers are looked for, besides the folder of the file that includes them: the program's folder
// and the project's include/ folder.
std::vector<fs::path> program_include_dirs(const fs::path& main_file) {
  std::vector<fs::path> dirs{main_file.parent_path()};
  if (const auto include = project_include(main_file); include && *include != dirs.front()) dirs.push_back(*include);
  return dirs;
}

[[nodiscard]] bool is_header(const fs::path& path) {
  const std::string ext = path.extension().string();
  return ext == ".h" || ext == ".hpp" || ext == ".hh" || ext == ".hxx" || ext == ".inc";
}

// The headers a program is made from besides its sources: those beside each source file, and everything under the
// program's include/ folder.
[[nodiscard]] std::vector<fs::path> program_headers(const Program& program) {
  std::vector<fs::path> headers;
  std::error_code ec;
  for (const auto& source : program.sources) {
    for (const auto& entry : fs::directory_iterator(source.parent_path(), ec)) {
      if (is_header(entry.path()) && headers.size() < 512) headers.push_back(entry.path());
    }
  }
  if (const auto include = project_include(program.sources.front())) {
    for (const auto& entry : fs::recursive_directory_iterator(*include, ec)) {
      if (entry.is_regular_file(ec) && is_header(entry.path()) && headers.size() < 512) headers.push_back(entry.path());
    }
  }
  return headers;
}

// True when the built program is newer than its sources and the headers beside them, so nothing
// needs to be looked at by the build tool at all.
[[nodiscard]] bool up_to_date(const fs::path& binary, const Program& program) {
  std::error_code ec;
  const auto built = fs::last_write_time(binary, ec);
  if (ec) return false;
  for (const auto& source : program.sources) {
    const auto when = fs::last_write_time(source, ec);
    if (ec || when > built) return false;
  }
  for (const auto& header : program_headers(program)) {
    if (fs::last_write_time(header, ec) > built) return false;
  }
  return true;
}

// A hash of what the program is made from: its sources and the headers beside them. File times are
// not enough on their own: a file written within a second of the last build can look unchanged to the
// build tool, and a program that is edited and run in a loop must always run its latest text.
[[nodiscard]] std::string content_hash(const Program& program) {
  std::uint64_t h = 0xcbf29ce484222325ULL;
  const auto feed = [&h](std::string_view text) {
    for (const char ch : text) {
      h ^= static_cast<unsigned char>(ch);
      h *= 0x100000001b3ULL;
    }
  };
  std::vector<fs::path> files(program.sources);
  for (auto& header : program_headers(program)) files.push_back(std::move(header));
  std::sort(files.begin(), files.end());
  files.erase(std::unique(files.begin(), files.end()), files.end());
  for (const auto& file : files) {
    feed(slashes(file));
    feed(read_text(file));
  }
  constexpr std::string_view digits = "0123456789abcdef";
  std::string out;
  for (int shift = 60; shift >= 0; shift -= 4) out += digits[(h >> shift) & 0xF];
  return out;
}

// What each program was last built from, by content hash.
[[nodiscard]] std::map<std::string, std::string> read_built(const fs::path& work) {
  std::map<std::string, std::string> out;
  std::ifstream in(work / "built.txt");
  std::string id, hash;
  while (in >> id >> hash) out[id] = hash;
  return out;
}

void write_built(const fs::path& work, const std::map<std::string, std::string>& built) {
  std::string text;
  for (const auto& [id, hash] : built) text += id + " " + hash + "\n";
  write_if_changed(work / "built.txt", text);
}

// A program whose text changed must be compiled again even if the build tool cannot tell: take its
// object files away so there is nothing to mistake for current.
void forget_objects(const fs::path& build, const std::string& id) {
  std::error_code ec;
  const fs::path dir = build / "CMakeFiles" / ("p_" + id + ".dir");
  if (!fs::is_directory(dir, ec)) return;
  for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
    const std::string ext = entry.path().extension().string();
    if (entry.is_regular_file(ec) && (ext == ".o" || ext == ".obj")) fs::remove(entry.path(), ec);
  }
}

// The file that implements a header: beside it with the same name (bs.h, bs.cpp), or in the project's src/ folder at the
// path the header has under include/ (include/stochastic_vol/bs.h -> src/stochastic_vol/bs.cpp), with the leading folders
// dropped as projects do (include/banking/io/data_loader.h -> src/io/data_loader.cpp, src/data_loader.cpp), or, failing
// those, the only file of that name anywhere under src/.
std::optional<fs::path> implementation_of(const fs::path& header, const std::vector<fs::path>& include_dirs) {
  const char* const suffixes[] = {".cpp", ".cc", ".cxx"};
  std::vector<fs::path> candidates;
  for (const char* ext : suffixes) {
    fs::path beside = header;
    beside.replace_extension(ext);
    candidates.push_back(beside);
  }
  std::vector<fs::path> src_dirs;
  for (const auto& dir : include_dirs) {
    // Compared as written, not with symlinks resolved: a header reached through a linked include folder still sits under it.
    const fs::path relative = fs::absolute(header).lexically_normal().lexically_relative(fs::absolute(dir).lexically_normal());
    if (relative.empty() || *relative.begin() == "..") continue;
    const fs::path root = dir.filename() == "include" ? dir.parent_path() : dir;
    const fs::path src = root / "src";
    src_dirs.push_back(src);
    std::vector<fs::path> parts(relative.begin(), relative.end());
    for (std::size_t drop = 0; drop < parts.size(); ++drop) {
      fs::path rest;
      for (std::size_t i = drop; i < parts.size(); ++i) rest /= parts[i];
      for (const char* ext : suffixes) {
        fs::path candidate = src / rest;
        candidate.replace_extension(ext);
        candidates.push_back(candidate);
      }
    }
  }
  for (const auto& candidate : candidates) {
    if (fs::is_regular_file(candidate)) return fs::absolute(candidate);
  }
  // The only file with the header's name under src/.
  const std::string stem = header.stem().string();
  for (const auto& src : src_dirs) {
    if (!fs::is_directory(src)) continue;
    std::vector<fs::path> found;
    std::error_code ec;
    for (const auto& entry : fs::recursive_directory_iterator(src, ec)) {
      if (!entry.is_regular_file(ec) || entry.path().stem() != stem) continue;
      const std::string ext = entry.path().extension().string();
      if (ext == ".cpp" || ext == ".cc" || ext == ".cxx") found.push_back(entry.path());
    }
    if (found.size() == 1) return fs::absolute(found.front());
  }
  return std::nullopt;
}

// The files of one program: the file named (the one with main()), then, for every local header it includes ("..."
// includes, followed through the files they bring in), the implementation file beside that header with the same name
// (helpers.h -> helpers.cpp). A file that implements a header is never named: it comes with the header.
std::vector<fs::path> program_files(const fs::path& main_file) {
  static const std::regex local_include(R"re(^\s*#\s*include\s*"([^"]+)")re");
  const std::vector<fs::path> include_dirs = program_include_dirs(main_file);
  std::vector<fs::path> files{main_file};
  std::vector<fs::path> pending{main_file};
  std::vector<fs::path> seen{fs::weakly_canonical(main_file)};
  const auto visit = [&](const fs::path& path) {
    const fs::path canonical = fs::weakly_canonical(path);
    if (std::find(seen.begin(), seen.end(), canonical) != seen.end()) return false;
    seen.push_back(canonical);
    pending.push_back(path);
    return true;
  };
  while (!pending.empty()) {
    const fs::path file = pending.back();
    pending.pop_back();
    std::istringstream lines(read_text(file));
    std::string line;
    std::smatch m;
    while (std::getline(lines, line)) {
      if (!std::regex_search(line, m, local_include)) continue;
      fs::path header = file.parent_path() / m[1].str();
      for (const auto& dir : include_dirs) {
        if (fs::is_regular_file(header)) break;
        header = dir / m[1].str();
      }
      if (!fs::is_regular_file(header) || !visit(header)) continue;
      if (const auto implementation = implementation_of(header, include_dirs); implementation && visit(*implementation)) {
        files.push_back(*implementation);
      }
    }
  }
  return files;
}

// One program of a request: the file named and the files found with it.
struct BuildRequest;
BuildRequest program_request(const BuildRequest& request, const fs::path& main_file);

// What `pluss run` and `pluss check` were asked for.
struct BuildRequest {
  std::vector<fs::path> sources;
  std::vector<std::string> program_args;
  std::string type = "RelWithDebInfo";
  bool verbose = false, clean = false;
};

// How a build went: the stage it stopped at ("configure", "build" or "done"), the program when it was made, and what
// the tools printed (when it was captured).
struct Built {
  std::string stage;
  std::optional<fs::path> binary;
  std::string output;
};

// Reads the options both commands share. `extra` takes an option the command has of its own and says whether it did.
// The first word that is not a source file (or everything after "--") is the program's own arguments.
std::optional<BuildRequest> read_request(const std::string& command, const std::vector<std::string>& args,
                                         const std::function<bool(const std::string&)>& extra) {
  BuildRequest request;
  bool options = true;
  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string& arg = args[i];
    if (options && arg == "--") {
      options = false;
      for (std::size_t j = i + 1; j < args.size(); ++j) request.program_args.push_back(args[j]);
      break;
    }
    if (options && arg == "--release") request.type = "Release";
    else if (options && arg == "--debug") request.type = "Debug";
    else if (options && arg == "--verbose") request.verbose = true;
    else if (options && arg == "--clean") request.clean = true;
    else if (options && extra(arg)) continue;
    else if (options && arg.rfind("--", 0) == 0) {
      std::cerr << "pluss " << command << ": unknown option '" << arg << "' (see: pluss)\n";
      return std::nullopt;
    } else if (is_source(arg) && request.program_args.empty()) {
      request.sources.push_back(fs::absolute(arg));
    } else {
      for (std::size_t j = i; j < args.size(); ++j) request.program_args.push_back(args[j]);
      break;
    }
  }
  if (request.sources.empty()) {
    std::cerr << "pluss " << command << ": give a .cpp file, for example: pluss " << command << " hello.cpp\n";
    return std::nullopt;
  }
  for (const auto& source : request.sources) {
    if (!fs::is_regular_file(source)) {
      std::cerr << "pluss " << command << ": '" << source.string() << "' is not a file\n";
      return std::nullopt;
    }
  }
  return request;
}

BuildRequest program_request(const BuildRequest& request, const fs::path& main_file) {
  BuildRequest one = request;
  one.sources = program_files(main_file);
  return one;
}

// What a failed link says in words, for the two mistakes that come from naming the wrong files: a file without main()
// (it implements a header, so it is found through that header's #include, never named), and two files with main().
std::string link_advice(const std::string& output, const fs::path& main_file) {
  const std::string name = main_file.filename().string();
  if (output.find("_main\"") != std::string::npos || output.find("undefined reference to `main'") != std::string::npos ||
      output.find("unresolved external symbol main") != std::string::npos) {
    return name + " has no int main(), so it is not a program. pluss run builds and runs programs; a file that "
                  "implements a header is built with every program that includes that header.";
  }
  if (output.find("duplicate symbol '_main'") != std::string::npos || output.find("multiple definition of `main'") != std::string::npos) {
    return name + " and a file it brings in both have int main(). A program has one; run each program by its own name.";
  }
  return {};
}

// Builds the program from its sources against this PlussII; `capture` keeps what CMake and the compiler print (for
// reporting it) instead of showing it.
Built build_program(const fs::path& prefix, const BuildRequest& request, bool capture) {
  const auto& sources = request.sources;
  const auto& type = request.type;
  const bool clean = request.clean;
  // One project per download and build type. Every program is a target of it, and they all reuse one
  // precompiled header of <pluss/pluss.h>, so only the first program pays for parsing the headers.
  const fs::path work = cache_root() / "run" / hash_hex(slashes(prefix) + "|" + PLUSS_VERSION_STRING + "|" + type);
  const fs::path build = work / "build";
  const WorkLock lock(work);
  if (clean) {
    std::error_code ignored;
    fs::remove_all(work / "build", ignored);
    fs::remove(work / "programs.txt", ignored);
  }

  Program program;
  program.id = hash_hex(slashes(sources.front()));  // the program is its file; the files found with it may change
  program.stem = sources.front().stem().string();
  program.sources = sources;

  // The programs run so far, so none of them is rebuilt when another is added; ones whose files are gone are dropped.
  std::vector<Program> known;
  {
    std::ifstream registry(work / "programs.txt");
    std::string line;
    while (std::getline(registry, line)) {
      const auto tab = line.find('\t');
      const auto tab2 = line.find('\t', tab == std::string::npos ? 0 : tab + 1);
      if (tab == std::string::npos || tab2 == std::string::npos) continue;
      Program other;
      other.id = line.substr(0, tab);
      other.stem = line.substr(tab + 1, tab2 - tab - 1);
      std::istringstream files(line.substr(tab2 + 1));
      std::string file;
      bool present = true;
      while (std::getline(files, file, ';')) {
        other.sources.emplace_back(file);
        present = present && fs::is_regular_file(file);
      }
      if (present && other.id != program.id) known.push_back(std::move(other));
    }
  }
  known.push_back(program);
  std::sort(known.begin(), known.end(), [](const Program& x, const Program& y) { return x.id < y.id; });
  std::string registry_text, project =
      "cmake_minimum_required(VERSION 3.28)\n"
      "project(pluss_run LANGUAGES CXX)\n"
      "set(CMAKE_CXX_STANDARD 20)\n"
      "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
      "set(CMAKE_CXX_EXTENSIONS OFF)\n"
      "find_package(Pluss CONFIG REQUIRED)\n"
      "file(WRITE ${CMAKE_BINARY_DIR}/anchor.cpp \"\")\n"
      "add_library(pluss_pch STATIC ${CMAKE_BINARY_DIR}/anchor.cpp)\n"
      "target_link_libraries(pluss_pch PUBLIC Pluss::PlussII)\n"
      "target_precompile_headers(pluss_pch PUBLIC <pluss/pluss.h>)\n";
  for (const auto& item : known) {
    std::string files;
    for (const auto& source : item.sources) files += (files.empty() ? "" : ";") + slashes(source);
    registry_text += item.id + "\t" + item.stem + "\t" + files + "\n";
    project += "add_executable(p_" + item.id;
    for (const auto& source : item.sources) project += "\n    \"" + slashes(source) + "\"";
    project += ")\ntarget_link_libraries(p_" + item.id + " PRIVATE pluss_pch Pluss::PlussII)\n";
    for (const auto& dir : program_include_dirs(item.sources.front())) {
      project += "target_include_directories(p_" + item.id + " PRIVATE \"" + slashes(dir) + "\")\n";
    }
    project +=
               "target_precompile_headers(p_" + item.id + " REUSE_FROM pluss_pch)\n"
               "set_target_properties(p_" + item.id + " PROPERTIES OUTPUT_NAME \"" + item.stem + "\" RUNTIME_OUTPUT_DIRECTORY \"${CMAKE_BINARY_DIR}/bin/" + item.id + "\"";
    for (const char* config : {"DEBUG", "RELEASE", "RELWITHDEBINFO", "MINSIZEREL"}) {
      project += std::string(" RUNTIME_OUTPUT_DIRECTORY_") + config + " \"${CMAKE_BINARY_DIR}/bin/" + item.id + "\"";
    }
    project += ")\n";
  }
  const bool changed = write_if_changed(work / "CMakeLists.txt", project);
  write_if_changed(work / "programs.txt", registry_text);

  const fs::path bin = build / "bin" / program.id;
  auto built_hashes = read_built(work);
  const std::string hash = content_hash(program);
  const bool same_text = built_hashes.count(program.id) != 0 && built_hashes[program.id] == hash;
  // Nothing to build when the program was made from exactly this text and nothing is newer.
  if (!changed && !clean && same_text) {
    if (const auto existing = built_program(bin, program.stem); existing && up_to_date(*existing, program)) {
      return {.stage = "done", .binary = existing};
    }
  }
  if (!same_text) forget_objects(build, program.id);

  if (changed || !fs::exists(build / "CMakeCache.txt")) {
    const Outcome configured = run_program(configure_args(work, build, prefix, type), capture);
    if (configured.code != 0) return {.stage = "configure", .output = configured.output};
  }
  const Outcome built = run_program({"cmake", "--build", slashes(build), "--config", type, "--target", "p_" + program.id, "--parallel"}, capture);
  if (built.code != 0) return {.stage = "build", .output = built.output};
  const auto binary = built_program(bin, program.stem);
  if (!binary) return {.stage = "build", .output = "the build finished but there is no program to run"};
  built_hashes[program.id] = hash;
  write_built(work, built_hashes);
  return {.stage = "done", .binary = binary};
}

void set_variable(const char* name, const char* value) {
#if defined(_WIN32)
  _putenv_s(name, value);
#else
  setenv(name, value, 1);
#endif
}

std::string html_escape(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char c : text) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default: out += c;
    }
  }
  return out;
}

std::string json_string(std::string_view text) {
  std::string out = "\"";
  for (const unsigned char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char buffer[8];
          std::snprintf(buffer, sizeof buffer, "\\u%04x", c);
          out += buffer;
        } else {
          out += static_cast<char>(c);
        }
    }
  }
  return out + "\"";
}

// ---- run --report: one page of everything the program showed ---------------------------------------

// What a program printed with PLUSS_NOTEBOOK set: plain text, and tables and plots handed back as HTML and SVG between
// marker lines ("\x1e<<pluss-mime <type> <bytes>>>" and then exactly that many bytes), the way the notebook kernel
// receives them.
struct Shown {
  std::string mime;  // empty for printed text
  std::string body;
};

std::vector<Shown> split_shown(const std::string& output) {
  std::vector<Shown> parts;
  const std::string marker = "\x1e<<pluss-mime ";
  std::size_t at = 0;
  while (at < output.size()) {
    const auto found = output.find(marker, at);
    const auto text_end = found == std::string::npos ? output.size() : found;
    if (text_end > at) parts.push_back({"", output.substr(at, text_end - at)});
    if (found == std::string::npos) break;
    const auto close = output.find(">>\n", found);
    if (close == std::string::npos) {
      parts.push_back({"", output.substr(found)});
      break;
    }
    std::istringstream header(output.substr(found + marker.size(), close - found - marker.size()));
    std::string mime;
    std::size_t bytes = 0;
    header >> mime >> bytes;
    const auto body_start = close + 3;
    parts.push_back({mime, output.substr(body_start, std::min(bytes, output.size() - body_start))});
    at = body_start + bytes;
  }
  return parts;
}

std::string read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string now_text() {
  const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  char buffer[64];
  std::strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M:%S", std::localtime(&now));
  return buffer;
}

// The page: what was run and how it ended, then everything it printed and showed in order, then its source.
std::string report_page(const BuildRequest& request, const std::vector<Shown>& parts, int code) {
  std::string title = request.sources.front().filename().string();
  std::string page =
      "<!doctype html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
      "<title>" + html_escape(title) + " &middot; PlussII run</title><style>"
      ":root{color-scheme:light dark;--fg:#1d2330;--muted:#667085;--line:#d0d5dd;--card:#f8f9fb;--ok:#127a3e;--bad:#c4320a}"
      "@media (prefers-color-scheme:dark){:root{--fg:#e6e8ec;--muted:#98a2b3;--line:#344054;--card:#161b26}}"
      "body{font:15px/1.5 -apple-system,Segoe UI,sans-serif;color:var(--fg);max-width:1100px;margin:2em auto;padding:0 16px}"
      "h1{font-size:1.4em;margin:0}.meta{color:var(--muted);margin:.3em 0 1.5em}.ok{color:var(--ok)}.bad{color:var(--bad)}"
      "pre{background:var(--card);border:1px solid var(--line);border-radius:6px;padding:.7em 1em;overflow:auto;"
      "font:13px/1.45 ui-monospace,Menlo,monospace;margin:.6em 0}"
      ".shown{border:1px solid var(--line);border-radius:6px;padding:.5em;margin:.8em 0;overflow:auto}"
      "details{margin-top:2em}summary{cursor:pointer;color:var(--muted)}</style></head><body>";
  page += "<h1>" + html_escape(title) + "</h1><div class=\"meta\">run " + html_escape(now_text()) + " &middot; " +
          html_escape(request.type) + " &middot; PlussII " + PLUSS_VERSION_STRING + " &middot; " +
          (code == 0 ? "<span class=\"ok\">finished (exit code 0)</span>"
                     : "<span class=\"bad\">ended with exit code " + std::to_string(code) + "</span>") +
          "</div>";
  std::size_t shown = 0;
  for (const auto& part : parts) {
    if (part.mime.empty()) {
      if (part.body.find_first_not_of(" \n\r\t") != std::string::npos) page += "<pre>" + html_escape(part.body) + "</pre>";
    } else if (part.mime == "text/html" || part.mime == "image/svg+xml") {
      page += "<div class=\"shown\">" + part.body + "</div>";
      ++shown;
    } else {
      page += "<pre>(" + html_escape(part.mime) + " output, " + std::to_string(part.body.size()) + " bytes)</pre>";
    }
  }
  if (parts.empty()) page += "<p class=\"meta\">The program printed nothing.</p>";
  for (const auto& source : request.sources) {
    page += "<details><summary>Source: " + html_escape(source.string()) + "</summary><pre>" +
            html_escape(read_file(source)) + "</pre></details>";
  }
  return page + "</body></html>\n";
}

// pluss run --parallel: every program is built first (one after another: they share one build, which uses every core
// already), and if all build, they run at the same time. Each one's output is kept apart and printed whole, in the order
// the programs were named, so lines of two programs never mix. The exit code is the first program's that failed.
int run_parallel(const fs::path& prefix, const BuildRequest& request, bool report) {
  std::vector<BuildRequest> programs;
  std::vector<std::vector<std::string>> commands;
  for (const auto& main_file : request.sources) {
    BuildRequest one = program_request(request, main_file);
    const Built built = build_program(prefix, one, /*capture=*/!one.verbose);
    if (built.stage != "done") {
      const std::string advice = built.stage == "configure" ? std::string() : link_advice(built.output, main_file);
      if (!advice.empty()) std::cerr << "pluss: " << advice << "\n";
      else std::cerr << built.output << "\npluss: the build of " << main_file.filename().string() << " failed; nothing was run.\n";
      return 1;
    }
    std::vector<std::string> command{built.binary->string()};
    for (const auto& arg : request.program_args) command.push_back(arg);
    programs.push_back(std::move(one));
    commands.push_back(std::move(command));
  }
  if (report) set_variable("PLUSS_NOTEBOOK", "1");
  std::vector<Outcome> outcomes(commands.size());
  {
    std::vector<std::thread> running;
    for (std::size_t i = 0; i < commands.size(); ++i) {
      running.emplace_back([&, i] { outcomes[i] = run_program(commands[i], /*capture=*/true); });
    }
    for (auto& thread : running) thread.join();
  }
  int code = 0;
  for (std::size_t i = 0; i < outcomes.size(); ++i) {
    const auto& main_file = request.sources[i];
    std::cout << "== " << main_file.filename().string() << " (exit code " << outcomes[i].code << ")\n";
    const auto parts = split_shown(outcomes[i].output);
    std::size_t shown = 0;
    for (const auto& part : parts) {
      if (part.mime.empty()) std::cout << part.body;
      else ++shown;
    }
    if (!outcomes[i].output.empty() && outcomes[i].output.back() != '\n') std::cout << "\n";
    std::cout.flush();
    if (report) {
      const fs::path page = fs::absolute(main_file.stem().string() + "-report.html");
      std::ofstream(page, std::ios::binary) << report_page(programs[i], parts, outcomes[i].code);
      std::cerr << "pluss: wrote the report to " << page.string() << " (" << shown
                << (shown == 1 ? " table or plot" : " tables and plots") << ")\n";
    }
    if (code == 0 && outcomes[i].code != 0) code = outcomes[i].code;
  }
  return code;
}

int command_run(const std::vector<std::string>& args) {
  const fs::path prefix = sdk_prefix();
  if (prefix.empty()) {
    std::cerr << "pluss: this program must stay in the bin folder of the extracted PlussII download.\n";
    return 2;
  }
  std::optional<fs::path> report;
  bool parallel = false;
  const auto request = read_request("run", args, [&](const std::string& arg) {
    if (arg == "--parallel") return parallel = true;
    if (arg == "--report") {
      report = fs::path();  // named after the program, in the current folder
      return true;
    }
    if (arg.rfind("--report=", 0) == 0) {
      report = fs::absolute(arg.substr(9));
      return true;
    }
    return false;
  });
  if (!request) return 2;
  if (report && !report->empty() && request->sources.size() > 1) {
    std::cerr << "pluss run: --report=page.html names one page; with several programs use --report (one page each)\n";
    return 2;
  }
  if (parallel && request->sources.size() > 1) return run_parallel(prefix, *request, report.has_value());
  // Each file named is a program of its own: built and run one after another, stopping at the first that fails.
  for (const auto& main_file : request->sources) {
    const BuildRequest one = program_request(*request, main_file);
    const Built built = build_program(prefix, one, /*capture=*/!one.verbose);
    if (built.stage == "configure") {
      std::cerr << built.output << "\npluss: CMake could not set up the build. Run 'pluss doctor' to see what is missing.\n";
      return 1;
    }
    if (built.stage != "done") {
      const std::string advice = link_advice(built.output, main_file);
      if (!advice.empty()) std::cerr << "pluss: " << advice << "\n";
      else std::cerr << built.output << "\npluss: the build of " << main_file.filename().string() << " failed.\n";
      return 1;
    }
    std::vector<std::string> command{built.binary->string()};
    for (const auto& arg : request->program_args) command.push_back(arg);
    if (request->sources.size() > 1) std::cerr << "pluss: running " << main_file.filename().string() << "\n";
    if (!report) {
      const int code = run_program(command, /*capture=*/false).code;
      if (code != 0) return code;
      continue;
    }
    // Tables and plots come back as HTML and SVG instead of opening windows, as in a notebook.
    set_variable("PLUSS_NOTEBOOK", "1");
    const Outcome ran = run_program(command, /*capture=*/true);
    const auto parts = split_shown(ran.output);
    std::size_t shown = 0;
    for (const auto& part : parts) {
      if (part.mime.empty()) std::cout << part.body;
      else ++shown;
    }
    std::cout.flush();
    const fs::path page = report->empty() ? fs::absolute(main_file.stem().string() + "-report.html") : *report;
    std::ofstream(page, std::ios::binary) << report_page(one, parts, ran.code);
    std::cerr << "pluss: wrote the report to " << page.string() << " (" << shown
              << (shown == 1 ? " table or plot" : " tables and plots") << ", exit code " << ran.code << ")\n";
    if (ran.code != 0) return ran.code;
  }
  return 0;
}

// ---- check: build without running, and say what is wrong where -------------------------------------

struct Diagnostic {
  std::string file, severity, message;
  int line = 0, column = 0;
};

// The compiler's and linker's complaints, from what the build printed: "file:line:col: error: message" (clang, GCC),
// "file(line,col): error ...: message" (MSVC) and the linker's missing symbols.
std::vector<Diagnostic> read_diagnostics(const std::string& output) {
  static const std::regex unix_style(R"(^(.+?):(\d+):(\d+): (fatal error|error|warning|note): (.*)$)");
  static const std::regex msvc_style(R"(^(.+?)\((\d+),(\d+)\): (fatal error|error|warning|note) [A-Z]*\d*: (.*)$)");
  static const std::regex linker(R"((undefined reference to .*|Undefined symbols for architecture .*|unresolved external symbol .*|ld: .*|lld-link: error: .*))");
  std::vector<Diagnostic> found;
  std::istringstream lines(output);
  std::string line;
  while (std::getline(lines, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::smatch m;
    if (std::regex_match(line, m, unix_style) || std::regex_match(line, m, msvc_style)) {
      Diagnostic d;
      d.file = m[1];
      d.line = std::stoi(m[2]);
      d.column = std::stoi(m[3]);
      d.severity = m[4] == "fatal error" ? "error" : std::string(m[4]);
      d.message = m[5];
      found.push_back(std::move(d));
    } else if (std::regex_search(line, m, linker)) {
      found.push_back({.file = "", .severity = "error", .message = m[1]});
    }
  }
  return found;
}

int command_check(const std::vector<std::string>& args) {
  const fs::path prefix = sdk_prefix();
  if (prefix.empty()) {
    std::cerr << "pluss: this program must stay in the bin folder of the extracted PlussII download.\n";
    return 2;
  }
  bool json = false, from_stdin = false;
  std::vector<std::string> rest;
  for (const auto& arg : args) {
    if (arg == "-") from_stdin = true;
    else rest.push_back(arg);
  }
  if (from_stdin) {
    // The code comes on standard input: it is kept in a file of its own, so the build can point at its lines.
    const fs::path snippet = cache_root() / "check" / "snippet.cpp";
    fs::create_directories(snippet.parent_path());
    std::ofstream(snippet, std::ios::binary) << std::string(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
    rest.insert(rest.begin(), snippet.string());
  }
  const auto request = read_request("check", rest, [&](const std::string& arg) {
    if (arg == "--json") return json = true;
    return false;
  });
  if (!request) return 2;
  // Each file named is a program of its own and is checked on its own; with --json, several give a list.
  std::vector<std::string> answers;
  bool all_ok = true;
  for (const auto& main_file : request->sources) {
    const BuildRequest one = program_request(*request, main_file);
    const Built built = build_program(prefix, one, /*capture=*/true);
    const auto diagnostics = read_diagnostics(built.output);
    const bool ok = built.stage == "done";
    all_ok = all_ok && ok;
    const std::string advice = ok ? std::string() : link_advice(built.output, main_file);
    if (json) {
      std::string out = "{\"file\": " + json_string(main_file.string()) + ", \"ok\": " + (ok ? "true" : "false") +
                        ", \"stage\": " + json_string(built.stage) + ", \"diagnostics\": [";
      for (std::size_t i = 0; i < diagnostics.size(); ++i) {
        const auto& d = diagnostics[i];
        out += std::string(i ? ", " : "") + "{\"file\": " + json_string(d.file) + ", \"line\": " + std::to_string(d.line) +
               ", \"column\": " + std::to_string(d.column) + ", \"severity\": " + json_string(d.severity) +
               ", \"message\": " + json_string(d.message) + "}";
      }
      out += "]";
      if (!advice.empty()) out += ", \"advice\": " + json_string(advice);
      // When nothing could be read as a diagnostic (CMake itself failed, say), the raw output says what happened.
      if (!ok && diagnostics.empty() && advice.empty()) out += ", \"output\": " + json_string(built.output);
      answers.push_back(out + "}");
      continue;
    }
    if (ok) {
      std::cout << "ok: " << main_file.filename().string() << " compiles and links against PlussII " << PLUSS_VERSION_STRING << "\n";
      continue;
    }
    if (!advice.empty()) {
      std::cerr << main_file.filename().string() << ": " << advice << "\n";
    } else if (diagnostics.empty()) {
      std::cerr << built.output << "\n";
    } else {
      for (const auto& d : diagnostics) {
        if (!d.file.empty()) std::cerr << d.file << ":" << d.line << ":" << d.column << ": ";
        std::cerr << d.severity << ": " << d.message << "\n";
      }
    }
    std::cerr << "pluss check: " << (built.stage == "configure" ? "CMake could not set up the build" : "the build failed")
              << " (" << main_file.filename().string() << ")\n";
  }
  if (json) {
    if (answers.size() == 1) {
      std::cout << answers.front() << "\n";
    } else {
      std::cout << "[";
      for (std::size_t i = 0; i < answers.size(); ++i) std::cout << (i ? ", " : "") << answers[i];
      std::cout << "]\n";
    }
  }
  return all_ok ? 0 : 1;
}

[[nodiscard]] bool valid_name(std::string_view name) {
  if (name.empty() || name == "." || name == "..") return false;
  return std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) != 0 || c == '_' || c == '-'; });
}

int command_new(const std::vector<std::string>& args) {
  const fs::path prefix = sdk_prefix();
  if (prefix.empty()) {
    std::cerr << "pluss: this program must stay in the bin folder of the extracted PlussII download.\n";
    return 2;
  }
  if (args.size() != 1 || !valid_name(args[0])) {
    std::cerr << "pluss new: give one project name made of letters, digits, '_' and '-', for example: pluss new myproject\n";
    return 2;
  }
  const std::string& name = args[0];
  const fs::path dir = fs::absolute(name);
  if (fs::exists(dir) && !fs::is_empty(dir)) {
    std::cerr << "pluss new: '" << dir.string() << "' already exists and is not empty\n";
    return 1;
  }
  std::string target = name;
  std::replace(target.begin(), target.end(), '-', '_');

  write_if_changed(dir / "CMakeLists.txt",
                   "cmake_minimum_required(VERSION 3.28)\n"
                   "project(" + target + " LANGUAGES CXX)\n\n"
                   "set(CMAKE_CXX_STANDARD 20)\n"
                   "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
                   "set(CMAKE_CXX_EXTENSIONS OFF)\n"
                   "if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)\n"
                   "  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING \"Build type\" FORCE)\n"
                   "endif()\n\n"
                   "find_package(Pluss CONFIG REQUIRED)\n\n"
                   "add_executable(" + target + " main.cpp)\n"
                   "target_link_libraries(" + target + " PRIVATE Pluss::PlussII)\n");
  write_if_changed(dir / "main.cpp",
                   "#include <pluss/pluss.h>\n"
                   "#include <pluss/tils/kit/datastore.h>\n\n"
                   "#include <iostream>\n\n"
                   "int main() {\n"
                   "  // A built-in dataset; pluss::loader::datastores() lists the others.\n"
                   "  auto sales = pluss::loader::datastore(\"sales\").frame();\n"
                   "  std::cout << sales.head(6) << '\\n';\n"
                   "  std::cout << sales.describe() << '\\n';\n"
                   "}\n");
  write_if_changed(dir / "CMakePresets.json",
                   "{\n"
                   "  \"version\": 6,\n"
                   "  \"configurePresets\": [\n"
                   "    {\n"
                   "      \"name\": \"default\",\n"
                   "      \"binaryDir\": \"${sourceDir}/build\",\n"
                   "      \"cacheVariables\": {\n"
                   "        \"CMAKE_PREFIX_PATH\": \"" + slashes(prefix) + "\",\n"
                   "        \"CMAKE_BUILD_TYPE\": \"RelWithDebInfo\"\n"
                   "      }\n"
                   "    }\n"
                   "  ],\n"
                   "  \"buildPresets\": [ { \"name\": \"default\", \"configurePreset\": \"default\" } ]\n"
                   "}\n");
  write_if_changed(dir / ".gitignore", "build/\n");
  write_if_changed(dir / "README.md",
                   "# " + name + "\n\nA PlussII project.\n\n```sh\ncmake --preset default\ncmake --build --preset default\n./build/" + target + "\n```\n\n"
                   "The preset points CMake at the PlussII download this project was made with:\n`" + slashes(prefix) + "`.\n");
  std::cout << "created " << dir.string() << "\n\n  cd " << name << "\n  cmake --preset default\n  cmake --build --preset default\n  ./build/" << target << "\n";
  return 0;
}

// A small program that proves the whole chain: find the download, compile against it, link, run.
constexpr std::string_view kProbe =
    "#include <pluss/pluss.h>\n"
    "#include <pluss/tils/info.h>\n"
    "#include <iostream>\n"
    "int main() {\n"
    "  std::cout << pluss::tils::info::describe();\n"
    "  auto x = pluss::make_series({1.0, 2.0, 3.0});\n"
    "  std::cout << \"sum:       \" << x.sum().item<double>() << \"\\n\";\n"
    "}\n";

int command_doctor() {
  int problems = 0;
  const auto ok = [](const std::string& line) { std::cout << "  [ok]   " << line << "\n"; };
  const auto bad = [&](const std::string& line, const std::string& fix) {
    std::cout << "  [FAIL] " << line << "\n         " << fix << "\n";
    ++problems;
  };

  std::cout << "pluss " << PLUSS_VERSION_STRING << " (" << PLUSS_RELEASE_CHANNEL << ")\n\n";

  const fs::path prefix = sdk_prefix();
  if (prefix.empty()) {
    bad("the PlussII download", "this program must stay in the bin folder of the extracted download (it looks for include/pluss/pluss.h beside it)");
    return 1;
  }
  ok("PlussII download: " + prefix.string());
  if (fs::exists(prefix / "lib" / "cmake" / "Pluss" / "PlussConfig.cmake")) {
    ok("CMake package files found");
  } else {
    bad("CMake package files", "lib/cmake/Pluss/PlussConfig.cmake is missing from the download; extract the whole archive again");
  }

  const Outcome cmake = run_program({"cmake", "--version"}, true);
  if (cmake.code == 0) {
    std::string first = cmake.output.substr(0, cmake.output.find('\n'));
    int major = 0, minor = 0;
    const auto at = first.find_last_of(' ');
    if (at != std::string::npos && std::sscanf(first.c_str() + at + 1, "%d.%d", &major, &minor) == 2 && (major > 3 || (major == 3 && minor >= 28))) {
      ok(first);
    } else {
      bad(first, "PlussII needs CMake 3.28 or newer: install a newer CMake from cmake.org");
    }
  } else {
    bad("CMake", "'cmake' was not found on the PATH; install CMake 3.28 or newer from cmake.org");
    return 1;
  }

#if defined(__linux__)
  const Outcome zenity = run_program({"zenity", "--version"}, true);
  const Outcome kdialog = run_program({"kdialog", "--version"}, true);
  if (zenity.code == 0 || kdialog.code == 0) {
    ok("a file dialog for Save As (" + std::string(zenity.code == 0 ? "zenity" : "kdialog") + ")");
  } else {
    std::cout << "  [note] no zenity or kdialog: the PlussView Save As button will not be able to ask where to save\n";
  }
#endif

  // The real test: build and run a program against this download with this toolchain.
  const fs::path work = cache_root() / "doctor";
  std::error_code ignored;
  fs::remove_all(work, ignored);
  write_if_changed(work / "probe.cpp", std::string(kProbe));
  write_if_changed(work / "CMakeLists.txt",
                   "cmake_minimum_required(VERSION 3.28)\n"
                   "project(pluss_doctor LANGUAGES CXX)\n"
                   "set(CMAKE_CXX_STANDARD 20)\n"
                   "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
                   "set(CMAKE_CXX_EXTENSIONS OFF)\n"
                   "find_package(Pluss CONFIG REQUIRED)\n"
                   "add_executable(program probe.cpp)\n"
                   "target_link_libraries(program PRIVATE Pluss::PlussII)\n");
  const fs::path build = work / "build";
  const Outcome configured = run_program(configure_args(work, build, prefix, "RelWithDebInfo"), true);
  if (configured.code != 0) {
    bad("configuring a test project", "CMake could not find a working C++20 compiler or this download:\n" + configured.output);
    return 1;
  }
  ok("a C++ compiler was found and CMake can use this download");
  const Outcome built = run_program({"cmake", "--build", slashes(build), "--config", "RelWithDebInfo", "--parallel"}, true);
  if (built.code != 0) {
    bad("building a test program", "the compiler or linker failed:\n" + built.output);
    return 1;
  }
  ok("a test program compiled and linked against this download");
  auto program = built_program(build, "program");
  if (!program) program = built_program(build / "RelWithDebInfo", "program");  // a multi-configuration generator
  if (!program) {
    bad("running the test program", "the build finished but produced no program");
    return 1;
  }
  const Outcome ran = run_program({program->string()}, true);
  if (ran.code != 0) {
    bad("running the test program", "it exited with code " + std::to_string(ran.code) + ":\n" + ran.output);
    return 1;
  }
  ok("the test program ran");
  std::cout << "\n" << ran.output;
  std::cout << (problems == 0 ? "\nEverything needed is in place.\n" : "\nSome checks failed; see above.\n");
  std::cout << "To check the notebook kernel and VS Code instead, run: pluss kernel check\n";
  return problems == 0 ? 0 : 1;
}

// ---- kernel: the Jupyter kernel that comes with the download -------------------------------------

int command_kernel(const std::vector<std::string>& args) {
  // `install` registers the kernel; `check` checks it and the editor that talks to it. Both are one Python program each,
  // sharing the checks, and both stay in the download beside the kernel.
  const std::string what = args.empty() ? "" : args[0];
  if (what != "install" && what != "check" && what != "list" && what != "remove" &&
      what != "rename" && what != "clean" && what != "purge") {
    std::cerr << "usage: pluss kernel install [name] [--clang-repl path] [--sysroot path] [--yes]\n"
                 "       pluss kernel check [--name name] [--fix] [notebook.ipynb ...]\n"
                 "       pluss kernel list\n"
                 "       pluss kernel rename old new\n"
                 "       pluss kernel remove name [name ...]\n"
                 "       pluss kernel clean [--yes]\n"
                 "       pluss kernel purge [--yes]\n";
    return 2;
  }
  const fs::path prefix = sdk_prefix();
  const std::string file = what == "install" ? "install_kernel.py" : what == "check" ? "kernel_check.py" : "kernel_manage.py";
  const fs::path script = prefix / "share" / "pluss" / "notebook" / file;
  if (prefix.empty() || !fs::exists(script)) {
    std::cerr << "pluss: the notebook kernel files are not in this download (share/pluss/notebook/" << file << ").\n";
    return 1;
  }
#if defined(_WIN32)
  const char* default_python = "python";
#else
  const char* default_python = "python3";
#endif
  const char* chosen = std::getenv("PLUSS_PYTHON");
  std::vector<std::string> command{chosen != nullptr && *chosen != '\0' ? chosen : default_python, script.string(), "--prefix", prefix.string()};
  if (what != "install" && what != "check") command.push_back(what);  // kernel_manage.py takes the action itself
  command.insert(command.end(), args.begin() + 1, args.end());
  const auto outcome = run_program(command, false);
  if (outcome.code == 127 || outcome.code < 0) {
    std::cerr << "pluss: Python was not found. Install Python 3 (or set PLUSS_PYTHON to it) and run this again.\n";
    return 1;
  }
  return outcome.code;
}

}  // namespace

int main(int argc, char** argv) {
  std::vector<std::string> args(argv + 1, argv + argc);
  if (args.empty() || args[0] == "help" || args[0] == "--help" || args[0] == "-h") {
    usage();
    return args.empty() ? 2 : 0;
  }
  const std::string command = args[0];
  args.erase(args.begin());
  if (command == "run") return command_run(args);
  if (command == "check") return command_check(args);
  if (command == "new") return command_new(args);
  if (command == "kernel") return command_kernel(args);
  if (command == "doctor") return command_doctor();
  if (command == "version" || command == "--version") {
    std::cout << PLUSS_VERSION_STRING << " " << PLUSS_RELEASE_CHANNEL << "\n";
    return 0;
  }
  std::cerr << "pluss: unknown command '" << command << "'\n\n";
  usage();
  return 2;
}
