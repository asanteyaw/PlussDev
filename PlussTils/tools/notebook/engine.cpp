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

#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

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

  for (std::string line; std::getline(std::cin, line);) {
    if (line.empty()) continue;
    if (line == "%quit") break;
    try {
      if (line.rfind("%lib ", 0) == 0) {
        report_error((*interpreter)->LoadDynamicLibrary(line.substr(5).c_str()));
      } else if (line.rfind("%userlib ", 0) == 0) {
        load_user_library(line.substr(9));
      } else {
        report_error((*interpreter)->ParseAndExecute(line));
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
