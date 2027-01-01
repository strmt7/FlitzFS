#include "flitzfs/windows_path.hpp"
#include "flitzfs/directory_order.hpp"
#include <array>
#include <iostream>
#include <initializer_list>
#include <stdexcept>
#include <string>

int main() {
  try {
    for (const auto* path : {L"file.bin", L"C:\\temp\\file.flfs", L"D:/new.bin",
        L".\\fixture\\file", L"../fixture/file", L"\\temp\\file", L"folder/.hidden",
        L"folder/a.b.c", L"file.name with spaces", L"C:/data/\u0394\u03bf\u03ba\u03b9\u03bc\u03ae.bin"}) {
      if (!flitzfs::ordinary_windows_file_path(path)) throw std::runtime_error("ordinary path rejected");
    }
    for (const auto* path : {L"", L".", L"..", L"C:", L"C:relative", L"C:\\", L"folder/",
        L"\\\\.\\PhysicalDrive0", L"\\\\?\\C:\\data", L"\\??\\C:\\data", L"//server/share/file",
        L"\\/server/share/file", L"C://file", L"folder//file", L"file:stream", L"dir:stream/file",
        L"file\"name", L"file<name", L"file>name", L"file|name", L"file?name", L"file*name",
        L"CON", L"NUL.txt", L"PrN.tar.gz", L"Aux .txt", L"CONIN$", L"CONOUT$", L"CLOCK$",
        L"COM0", L"COM1.txt", L"LPT9", L"COM\u00b9.bin", L"LPT\u00b2.log", L"COM\u00b3",
        L"folder/NUL/file", L"folder./file", L"folder /file", L"file.", L"file ", L"folder/.."}) {
      if (flitzfs::ordinary_windows_file_path(path)) throw std::runtime_error("unsafe path accepted");
    }
    const auto nul = std::wstring(L"safe.bin") + wchar_t(0) + L"other.bin";
    if (flitzfs::ordinary_windows_file_path(nul)) throw std::runtime_error("embedded NUL accepted");
    for (wchar_t control = 1; control < 32; ++control)
      if (flitzfs::ordinary_windows_file_path(std::wstring(L"safe") + control + L".bin"))
        throw std::runtime_error("control character accepted");
    if (flitzfs::ordinary_windows_file_path(std::wstring(256, L'a')) ||
        flitzfs::ordinary_windows_file_path(std::wstring(32768, L'a')))
      throw std::runtime_error("name or path budget bypassed");
    // The existing source/path gate still accepts ordinary "../fixture/file"
    // above. New output admission is separately componentized and refuses
    // traversal instead of normalizing it or reinterpreting a device namespace.
    struct ExpectedPlan {
      std::wstring_view path, cwd, root;
      std::vector<std::wstring> parent;
      std::wstring_view leaf;
    };
    const std::array<ExpectedPlan, 8> plans{{
      {L"c:/alpha/./new.bin", L"", L"C:\\", {L"alpha"}, L"new.bin"},
      {L"D:\\file.bin", L"not-used", L"D:\\", {}, L"file.bin"},
      {L"nested/.hidden", L"e:\\work\\snap", L"E:\\", {L"work", L"snap", L"nested"}, L".hidden"},
      {L".\\file", L"F:\\", L"F:\\", {}, L"file"},
      {L"\\temp\\leaf", L"g:/elsewhere", L"G:\\", {L"temp"}, L"leaf"},
      {L"/rooted", L"G:\\", L"G:\\", {}, L"rooted"},
      {L"folder/a.b.c", L"H:/current", L"H:\\", {L"current", L"folder"}, L"a.b.c"},
      {L"I:/data/\u0394\u03bf\u03ba\u03b9\u03bc\u03ae.bin", L"", L"I:\\", {L"data"}, L"\u0394\u03bf\u03ba\u03b9\u03bc\u03ae.bin"}
    }};
    for (const auto& expected : plans) {
      const auto plan = flitzfs::plan_windows_new_output(expected.path, expected.cwd);
      if (!plan || plan->drive_root != expected.root || plan->parent_components != expected.parent ||
          plan->leaf != expected.leaf)
        throw std::runtime_error("ordinary output plan mismatch");
    }
    for (const auto* path : {L"..\\file", L"C:/a/../file", L"folder\\..\\leaf",
        L"\\..\\file", L".\\..\\file", L"", L".", L"..", L"C:", L"C:relative",
        L"C:\\", L"folder/", L"\\\\.\\PhysicalDrive0", L"\\\\?\\C:\\data",
        L"//server/share/file", L"file:stream", L"dir:stream/file", L"C://file",
        L"NUL.txt", L"folder/COM\u00b9.bin", L"file.", L"file "}) {
      if (flitzfs::plan_windows_new_output(path, L"C:\\private"))
        throw std::runtime_error("unsafe output path plan accepted");
    }
    for (const auto* cwd : {L"", L"relative", L"C:", L"//server/share",
        L"\\\\?\\C:\\data", L"C:\\nested\\..\\private", L"C:\\.\\private",
        L"C:\\private\\", L"C:\\NUL"}) {
      for (const auto* path : {L"relative.bin", L"\\rooted.bin"})
        if (flitzfs::plan_windows_new_output(path, cwd))
          throw std::runtime_error("unordinary current drive snapshot accepted");
    }
    const auto maximum_leaf = std::wstring(255, L'a');
    const auto maximum_plan = flitzfs::plan_windows_new_output(maximum_leaf, L"C:\\");
    if (!maximum_plan || maximum_plan->leaf != maximum_leaf ||
        flitzfs::plan_windows_new_output(std::wstring(256, L'a'), L"C:\\") ||
        flitzfs::plan_windows_new_output(nul, L"C:\\"))
      throw std::runtime_error("output component extent or NUL plan mismatch");
    auto long_parent = std::wstring(L"C:\\");
    for (unsigned i = 0; i != 127; ++i) {
      if (i != 0) long_parent += L"\\";
      long_parent += std::wstring(255, L'b');
    }
    // Root + 127 * 255 names + 126 separators = 32514 wide units.
    if (long_parent.size() != 32514 ||
        !flitzfs::plan_windows_new_output(std::wstring(252, L'c'), long_parent) ||
        flitzfs::plan_windows_new_output(std::wstring(253, L'c'), long_parent))
      throw std::runtime_error("combined output path budget mismatch");
    constexpr std::array<std::string_view, 8> ordered{
        ".", "..", " a.bin", "(a).bin", "-a.bin", ".hidden", "Alpha.bin", "Beta.bin"};
    for (std::size_t i = 0; i < ordered.size(); ++i)
      for (std::size_t j = 0; j < ordered.size(); ++j)
        if (flitzfs::directory_name_after(ordered[i], ordered[j]) != (i > j))
          throw std::runtime_error("directory marker ordering skipped or repeated an entry");
    if (flitzfs::directory_name_after("ALPHA.bin", "alpha.BIN") ||
        !flitzfs::directory_name_after("beta.bin", "ALPHA.bin"))
      throw std::runtime_error("directory marker case folding");
    std::cout << "PASS: lexical host path gate, device aliases, namespaces, streams and NUL; no OS I/O\n";
    return 0;
  } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
