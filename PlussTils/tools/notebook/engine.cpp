// The PlussII notebook engine: clang's incremental interpreter, like clang-repl, with one difference that matters in a
// notebook: an error a cell throws and does not catch is reported and the engine carries on, so the variables and
// functions of earlier cells stay, as they do in other notebooks. clang-repl ends instead, and everything is lost.
//
// It reads what the kernel sends one line at a time, as clang-repl does: "%lib <path>" loads a shared library,
// "%userlib <key> <path>" loads a library of the user's own code under a key, and loading the same key again replaces
// the library: cells run afterwards use the new code (cells that ran before keep what they had, as a rebound name in
// Python does). Anything else is compiled and run. Compiler arguments come after the program's name; "-Xcc" before one is accepted and
// dropped, so the kernel passes the same arguments it would give clang-repl. install_kernel.py builds it against the
// LLVM that provides clang-repl, with PLUSS_RESOURCE_DIR set to that clang's resource folder (its built-in headers).
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Interpreter/Interpreter.h>
#include <llvm/ExecutionEngine/Orc/Core.h>
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/Support/DynamicLibrary.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>

#include <pthread.h>
#include <csetjmp>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <sys/time.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <sys/ucontext.h>
#elif defined(__linux__)
#include <link.h>
#include <ucontext.h>
#endif

#ifndef PLUSS_RESOURCE_DIR
#define PLUSS_RESOURCE_DIR ""
#endif

namespace {

// What the kernel reads as "the cell threw this": the same markers the prelude's last-resort handler writes.
void report_thrown(const std::string& what) {
  std::cerr << "\x1e<<pluss-uncaught>>" << what << "\x1e<<pluss-uncaught-end>>" << std::endl;
}

// A library of the user's own code as the JIT sees it: it gives the JIT the library's functions when a cell asks for them,
// and remembers which names it gave, so that loading a newer library under the same key can take them back.
class UserLibrary final : public llvm::orc::DefinitionGenerator {
 public:
  UserLibrary(llvm::sys::DynamicLibrary library, char prefix) : library_(library), prefix_(prefix) {}

  llvm::Error tryToGenerate(llvm::orc::LookupState&, llvm::orc::LookupKind, llvm::orc::JITDylib& dylib,
                            llvm::orc::JITDylibLookupFlags, const llvm::orc::SymbolLookupSet& symbols) override {
    llvm::orc::SymbolMap found;
    for (const auto& entry : symbols) {
      llvm::StringRef text = *entry.first;
      if (prefix_ != '\0' && !text.empty() && text.front() == prefix_) text = text.drop_front();
      if (void* address = library_.getAddressOfSymbol(text.str().c_str())) {
        found[entry.first] = {llvm::orc::ExecutorAddr::fromPtr(address), llvm::JITSymbolFlags::Exported};
        defined_.insert(entry.first);
      }
    }
    if (found.empty()) return llvm::Error::success();
    return dylib.define(llvm::orc::absoluteSymbols(std::move(found)));
  }

  const llvm::orc::SymbolNameSet& defined() const { return defined_; }

 private:
  llvm::sys::DynamicLibrary library_;
  char prefix_;
  llvm::orc::SymbolNameSet defined_;
};

bool report_error(llvm::Error error) {
  if (!error) return false;
  llvm::logAllUnhandledErrors(std::move(error), llvm::errs(), "error: ");
  llvm::errs().flush();
  return true;
}

// ---- Stopping a running cell without losing the session --------------------------------------------------------------
//
// The kernel sends the engine SIGINT when the user stops a cell. The handler jumps out of the cell, back to the loop that
// reads the next line, so everything earlier cells made stays. It does so only when the thread is in code the JIT made: there
// no library holds a lock (not malloc's, not the output stream's) that the jump would leave locked. When the thread is
// inside a library (a long matrix product, say), the handler tries again a few milliseconds later, until the library returns
// into the cell's own code. What the cell was in the middle of is left as it was (a Python cell stopped by Stop is the same).

sigjmp_buf g_cell_jump;
pthread_t g_cell_thread;  // the thread that runs cells: the only one that may jump back to the loop
volatile sig_atomic_t g_cell_running = 0;
volatile sig_atomic_t g_interrupt_wanted = 0;
std::vector<std::pair<std::uintptr_t, std::uintptr_t>> g_library_code;  // where the loaded libraries' code is, set between cells

void find_library_code() {
  g_library_code.clear();
#if defined(__APPLE__)
  for (std::uint32_t i = 0; i < _dyld_image_count(); ++i) {
    const auto* header = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(i));
    if (header == nullptr || header->magic != MH_MAGIC_64) continue;
    const std::intptr_t slide = _dyld_get_image_vmaddr_slide(i);
    const auto* command = reinterpret_cast<const load_command*>(header + 1);
    for (std::uint32_t c = 0; c < header->ncmds; ++c) {
      if (command->cmd == LC_SEGMENT_64) {
        const auto* segment = reinterpret_cast<const segment_command_64*>(command);
        if (std::string(segment->segname, strnlen(segment->segname, 16)) == "__TEXT") {
          g_library_code.emplace_back(segment->vmaddr + slide, segment->vmaddr + slide + segment->vmsize);
        }
      }
      command = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(command) + command->cmdsize);
    }
  }
#elif defined(__linux__)
  dl_iterate_phdr(
      [](dl_phdr_info* info, std::size_t, void*) {
        for (int i = 0; i < info->dlpi_phnum; ++i) {
          const auto& header = info->dlpi_phdr[i];
          if (header.p_type == PT_LOAD && (header.p_flags & PF_X)) {
            g_library_code.emplace_back(info->dlpi_addr + header.p_vaddr, info->dlpi_addr + header.p_vaddr + header.p_memsz);
          }
        }
        return 0;
      },
      nullptr);
#endif
}

bool in_library_code(std::uintptr_t pc) {
  for (const auto& range : g_library_code) {
    if (pc >= range.first && pc < range.second) return true;
  }
  return false;
}

std::uintptr_t interrupted_pc(void* context) {
  const auto* uc = static_cast<const ucontext_t*>(context);
#if defined(__APPLE__) && defined(__arm64__)
  return static_cast<std::uintptr_t>(uc->uc_mcontext->__ss.__pc);
#elif defined(__APPLE__) && defined(__x86_64__)
  return static_cast<std::uintptr_t>(uc->uc_mcontext->__ss.__rip);
#elif defined(__linux__) && defined(__x86_64__)
  return static_cast<std::uintptr_t>(uc->uc_mcontext.gregs[REG_RIP]);
#elif defined(__linux__) && defined(__aarch64__)
  return static_cast<std::uintptr_t>(uc->uc_mcontext.pc);
#else
  (void)uc;
  return 0;
#endif
}

void retry_soon() {
  itimerval timer{};
  timer.it_value.tv_usec = 5000;
  setitimer(ITIMER_REAL, &timer, nullptr);
}

void on_interrupt(int signal_number, siginfo_t*, void* context) {
  if (signal_number == SIGINT) g_interrupt_wanted = 1;
  if (!g_cell_running || !g_interrupt_wanted) return;
  // A signal sent to the process can land on any thread (a parfor's worker, say). Only the thread that runs the cell may
  // jump, so the others pass it on.
  if (!pthread_equal(pthread_self(), g_cell_thread)) {
    pthread_kill(g_cell_thread, signal_number == SIGINT ? SIGALRM : signal_number);
    return;
  }
  if (interrupted_pc(context) != 0 && !in_library_code(interrupted_pc(context))) {
    g_interrupt_wanted = 0;
    g_cell_running = 0;
    siglongjmp(g_cell_jump, 1);
  }
  retry_soon();  // inside a library: look again shortly
}

void install_interrupt_handlers() {
  struct sigaction action{};
  action.sa_sigaction = on_interrupt;
  action.sa_flags = SA_SIGINFO | SA_RESTART;
  sigemptyset(&action.sa_mask);
  sigaction(SIGINT, &action, nullptr);
  sigaction(SIGALRM, &action, nullptr);
}

// Runs one line the way the loop does and says whether it was stopped from outside.
template <class Body>
bool run_stoppable(Body&& body) {
  if (sigsetjmp(g_cell_jump, 1) != 0) return true;
  g_interrupt_wanted = 0;
  g_cell_running = 1;
  body();
  g_cell_running = 0;
  return false;
}

}  // namespace

int main(int argc, const char** argv) {
  llvm::InitializeNativeTarget();
  llvm::InitializeNativeTargetAsmPrinter();

  std::vector<std::string> owned;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) != "-Xcc") owned.emplace_back(argv[i]);
  }
  bool has_resource_dir = false;
  for (const auto& arg : owned) has_resource_dir = has_resource_dir || arg.rfind("-resource-dir", 0) == 0;
  if (!has_resource_dir && *PLUSS_RESOURCE_DIR != '\0') {
    owned.emplace_back("-resource-dir");
    owned.emplace_back(PLUSS_RESOURCE_DIR);
  }
  std::vector<const char*> args;
  for (const auto& arg : owned) args.push_back(arg.c_str());

  clang::IncrementalCompilerBuilder builder;
  builder.SetCompilerArgs(args);
  auto compiler = builder.CreateCpp();
  if (!compiler) {
    report_error(compiler.takeError());
    return 1;
  }
  auto interpreter = clang::Interpreter::create(std::move(*compiler));
  if (!interpreter) {
    report_error(interpreter.takeError());
    return 1;
  }

  std::map<std::string, UserLibrary*> user_libraries;  // key -> the library loaded under it (owned by the JIT)

  // "%userlib <key> <path>": loads the library, replacing the one loaded under the same key.
  const auto load_user_library = [&](const std::string& request) {
    const auto space = request.find(' ');
    if (space == std::string::npos) {
      std::cerr << "error: %userlib needs a key and a path\n";
      return;
    }
    const std::string key = request.substr(0, space), path = request.substr(space + 1);
    auto jit = (*interpreter)->getExecutionEngine();
    if (!jit) {
      report_error(jit.takeError());
      return;
    }
    auto& dylib = jit->getMainJITDylib();
    if (const auto old = user_libraries.find(key); old != user_libraries.end()) {
      const llvm::orc::SymbolNameSet taken = old->second->defined();
      dylib.removeGenerator(*old->second);
      llvm::consumeError(dylib.remove(taken));  // names no cell asked for yet are simply not there
      user_libraries.erase(old);
    }
    std::string why;
    const auto library = llvm::sys::DynamicLibrary::getPermanentLibrary(path.c_str(), &why);
    if (!library.isValid()) {
      std::cerr << "error: could not load " << path << ": " << why << "\n";
      return;
    }
    auto generator = std::make_unique<UserLibrary>(library, jit->getDataLayout().getGlobalPrefix());
    user_libraries[key] = generator.get();
    dylib.addGenerator(std::move(generator));
  };

  find_library_code();
  g_cell_thread = pthread_self();
  install_interrupt_handlers();

  for (std::string line; std::getline(std::cin, line);) {
    if (line.empty()) continue;
    if (line == "%quit") break;
    try {
      if (line.rfind("%lib ", 0) == 0) {
        report_error((*interpreter)->LoadDynamicLibrary(line.substr(5).c_str()));
        find_library_code();
      } else if (line.rfind("%userlib ", 0) == 0) {
        load_user_library(line.substr(9));
        find_library_code();
      } else if (run_stoppable([&] { report_error((*interpreter)->ParseAndExecute(line)); })) {
        std::cerr << "\x1e<<pluss-interrupted>>" << std::endl;
        std::cout.clear();
        std::cerr.clear();
      }
    } catch (const std::exception& e) {
      report_thrown(e.what());
    } catch (...) {
      report_thrown("an exception that is not a std::exception");
    }
    std::cout.flush();
    std::cerr.flush();
  }
  return 0;
}
