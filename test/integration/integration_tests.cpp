#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <iterator>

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

    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(SECURITY_ATTRIBUTES);
    security.bInheritHandle = TRUE;
    security.lpSecurityDescriptor = nullptr;

    HANDLE outHandle = CreateFileA(
        stdoutFile.string().c_str(),
        GENERIC_WRITE, FILE_SHARE_READ, &security,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr
    );

    HANDLE errHandle = CreateFileA(
        stderrFile.string().c_str(),
        GENERIC_WRITE, FILE_SHARE_READ, &security,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr
    );

    if (outHandle == INVALID_HANDLE_VALUE ||
        errHandle == INVALID_HANDLE_VALUE) {
        if (outHandle != INVALID_HANDLE_VALUE) CloseHandle(outHandle);
        if (errHandle != INVALID_HANDLE_VALUE) CloseHandle(errHandle);
        return {-1, "", "Could not create output files."};
    }

    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = outHandle;
    startup.hStdError = errHandle;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION process{};

    std::string command =
        quote(compiler) + " " + quote(input) + " " + options;

    std::vector<char> commandBuffer(
        command.begin(), command.end()
    );
    commandBuffer.push_back('\0');

    const BOOL created = CreateProcessA(
        nullptr,
        commandBuffer.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &startup,
        &process
    );

    CloseHandle(outHandle);
    CloseHandle(errHandle);

    if (!created) {
        const DWORD error = GetLastError();
        return {
            -1, "",
            "CreateProcess failed. Windows error: " +
            std::to_string(error)
        };
    }

    WaitForSingleObject(process.hProcess, INFINITE);

    DWORD exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);

    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);

    return {
        static_cast<int>(exitCode),
        readFile(stdoutFile),
        readFile(stderrFile)
    };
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

    fs::remove_all(tempDir);

    std::cout << "\n-------------------------\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}
