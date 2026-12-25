#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <iterator>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace fs = std::filesystem;

int passed = 0;
int failed = 0;

void test(const std::string& name, bool condition) {
    if (condition) {
        ++passed;
        std::cout << "[PASS] " << name << '\n';
    } else {
        ++failed;
        std::cout << "[FAIL] " << name << '\n';
    }
}

std::string quote(const fs::path& path) {
    return "\"" + fs::absolute(path).string() + "\"";
}

std::string readFile(const fs::path& file) {
    std::ifstream input(file);
    if (!input) return "";
    return std::string(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()
    );
}

struct RunResult {
    int exitCode;
    std::string stdoutText;
    std::string stderrText;
};

RunResult runCompiler(
    const fs::path& compiler,
    const fs::path& input,
    const std::string& options,
    const fs::path& tempDir,
    const std::string& label
) {
    const fs::path stdoutFile = tempDir / (label + ".stdout");
    const fs::path stderrFile = tempDir / (label + ".stderr");

    const std::string command =
        quote(compiler) + " " + quote(input) + " " + options +
        " > " + quote(stdoutFile) + " 2> " + quote(stderrFile);

    const int status = std::system(command.c_str());
    if (status == -1) {
        return {-1, readFile(stdoutFile), "Could not launch compiler process."};
    }

#ifdef _WIN32
    const int exitCode = status;
#else
    const int exitCode = WIFEXITED(status)
        ? WEXITSTATUS(status)
        : (WIFSIGNALED(status) ? 128 + WTERMSIG(status) : status);
#endif

    return {exitCode, readFile(stdoutFile), readFile(stderrFile)};
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr
            << "Usage: integration_tests <compiler-path> <test-dir>\n";
        return 2;
    }

    const fs::path compiler = fs::absolute(argv[1]);
    const fs::path testDir = fs::absolute(argv[2]);

    const fs::path valid = testDir / "valid.bminor";
    const fs::path lexerErrors = testDir / "lexer_errors.bminor";
    const fs::path parserErrors = testDir / "parser_errors.bminor";

    if (!fs::exists(compiler) ||
        !fs::exists(valid) ||
        !fs::exists(lexerErrors) ||
        !fs::exists(parserErrors)) {
        std::cerr << "Compiler or test input files not found.\n";
        return 2;
    }

    const fs::path tempDir =
        fs::temp_directory_path() / "bminor-integration-tests";

    fs::remove_all(tempDir);
    fs::create_directories(tempDir);

    const RunResult validResult = runCompiler(
        compiler, valid, "--no-ansi", tempDir, "valid"
    );
    test("valid.bminor", validResult.exitCode == 0);

    const RunResult lexerResult = runCompiler(
        compiler, lexerErrors, "--no-ansi", tempDir, "lexer"
    );
    test("lexer_errors.bminor", lexerResult.exitCode == 1);

    const RunResult parserResult = runCompiler(
        compiler, parserErrors, "--no-ansi", tempDir, "parser"
    );
    test("parser_errors.bminor", parserResult.exitCode == 1);

    const fs::path htmlFile = tempDir / "highlighted.html";

    const RunResult htmlResult = runCompiler(
        compiler,
        valid,
        "--html " + quote(htmlFile) + " --no-ansi",
        tempDir,
        "html"
    );

    test("HTML output creation", htmlResult.exitCode == 0);

    test(
        "HTML output content",
        fs::exists(htmlFile) &&
        readFile(htmlFile).find("<pre>") != std::string::npos
    );

    const fs::path invalidHtml =
        tempDir / "missing-dir" / "out.html";

    const RunResult htmlErrorResult = runCompiler(
        compiler,
        valid,
        "--html " + quote(invalidHtml) + " --no-ansi",
        tempDir,
        "html_error"
    );

    test("HTML output path error", htmlErrorResult.exitCode == 2);

    std::cout << "\nACTUAL HTML ERROR MESSAGE:\n";
    std::cout << "[" << htmlErrorResult.stderrText << "]\n";

    test(
        "HTML output error message",
        htmlErrorResult.stderrText.find(
            "cannot create HTML output file"
        ) != std::string::npos
    );

    // Context-aware completion output and symbol details.
    const fs::path completionSource = tempDir / "completion.bminor";
    {
        std::ofstream out(completionSource);
        out << "sum: function integer (left: integer, right: integer) = { return left + right; }\n";
        out << "main: function integer () = {\n";
        out << "    localValue: integer = 1;\n";
        out << "    pri\n";
        out << "}\n";
    }
    const RunResult completionResult = runCompiler(
        compiler, completionSource, "--complete 4:8:pri --no-ansi",
        tempDir, "completion"
    );
    test("completion command exit", completionResult.exitCode == 0);
    test("completion label/kind/details columns",
         completionResult.stdoutText.find("LABEL") != std::string::npos &&
         completionResult.stdoutText.find("KIND") != std::string::npos &&
         completionResult.stdoutText.find("DETAILS") != std::string::npos);
    test("prefix completion suggests print",
         completionResult.stdoutText.find("print") != std::string::npos);

    const fs::path hoverSource = tempDir / "hover.bminor";
    {
        std::ofstream out(hoverSource);
        out << "sum: function integer (left: integer, right: integer) = { return left + right; }\n";
        out << "main: function integer () = { return sum(1, 2); }\n";
    }
    const RunResult hoverResult = runCompiler(
        compiler, hoverSource, "--hover 1:1 --no-ansi",
        tempDir, "hover"
    );
    test("function hover includes signature",
         hoverResult.exitCode == 0 &&
         hoverResult.stdoutText.find("sum(left: integer, right: integer) -> integer")
             != std::string::npos);

    // JSON diagnostics are machine-readable and include required location data.
    const RunResult jsonResult = runCompiler(
        compiler, lexerErrors, "--diagnostics-json --no-ansi",
        tempDir, "diagnostics_json"
    );
    test("JSON diagnostics report an error and source location",
         jsonResult.exitCode == 1 &&
         jsonResult.stdoutText.find("\"severity\": \"error\"") != std::string::npos &&
         jsonResult.stdoutText.find("\"file\"") != std::string::npos &&
         jsonResult.stdoutText.find("\"length\"") != std::string::npos);

    fs::remove_all(tempDir);

    std::cout << "\n-------------------------\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}
