# B-Minor Front-End - Phase 2

This repository contains a C++17 front end for the B-Minor language, including lexical analysis, parsing and AST construction, hierarchical symbol management, name resolution, static type checking, context-aware completion, symbol hover, syntax highlighting, and structured diagnostics.

## Build and test

The project uses CMake and has no external runtime dependencies.

### Windows PowerShell (MSYS2 / MinGW or another CMake C++ toolchain)

```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

## CLI examples

```text
bminor program.bminor --tokens
bminor program.bminor --ast
bminor program.bminor --symbols --no-ansi
bminor program.bminor --hover 12:7 --no-ansi
bminor program.bminor --complete 12:7:pri --no-ansi
bminor program.bminor --diagnostics-json
bminor program.bminor --strict-forward --no-ansi
```

`--complete` accepts a one-based line and column, with an optional prefix override. Its output uses `LABEL`, `KIND`, and `DETAILS` columns. Completion can run while the source is syntactically incomplete; temporary parser/name-resolution diagnostics are intentionally suppressed in completion mode.

`--diagnostics-json` emits a JSON array to standard output. Each record includes `severity`, `message`, `file`, `line`, `column`, `length`, and `phase` (`lexer`, `parser`, `name_resolution`, or `type_checking`). The process exits with status 1 when errors are present and 0 when there are no errors.

## Main implementation areas

- **Type checking and IntelliSense:** `include/Type.h`, `include/TypeChecker.h`, `src/Type.cpp`, `src/TypeChecker.cpp`, and the `Completion*` files.
- **Symbol table and name resolution:** `include/Symbol.h`, `include/Scope.h`, `include/SymbolTable.h`, `include/NameResolver.h`, `include/SymbolQuery.h`, `src/NameResolver.cpp`, and `src/SymbolQuery.cpp`.
- **Shared diagnostics:** `include/SemanticDiagnostic.h`, plus structured diagnostic producers in the lexer, parser, resolver, and type checker.

The detailed implementation documentation is available in `docs/` as two separate PDFs, divided by workstream.

## Final verification snapshot

The delivered source snapshot was validated with a fresh Linux Debug build using GNU C++ 14.2.0 and CMake 3.31.6:

- CTest: 7/7 test targets passed.
- CLI integration test binary: 12/12 checks passed.
- Semantic regression suite: 178/178 checks passed.
- Shell regression script: all listed lexer, parser, semantic, symbol-table, hover, completion and forward-reference checks passed.
- `git diff --check`: clean.

The integration harness was made portable by replacing its Windows-only process-launch dependency with standard `std::system` and platform-specific exit-status decoding. A native Windows rebuild was not performed in this execution environment; the included PowerShell/MSYS2 build instructions are provided for local verification.

The two workstream-specific PDF implementation references are included under `docs/`.
