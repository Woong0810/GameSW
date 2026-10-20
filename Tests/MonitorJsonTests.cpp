// Standalone source only; not executed. Link MonitorExport.cpp. Does not instantiate a disk writer.
#include "../SimpleGame/MonitorExport.h"
#include <cassert>

int main()
{
    assert(MonitorJson::Quote("a\"b\\c\n") == "\"a\\\"b\\\\c\\u000a\"");
    assert(MonitorJson::Quote(std::string_view("\0", 1)) == "\"\\u0000\"");
    assert(MonitorJson::Quote(L"바바리안") == "\"바바리안\"");
    assert(MonitorJson::Quote(L"<script>") == "\"<script>\""); // UI consumes strings via textContent, never HTML.
    assert(MonitorJson::Quote(std::wstring(1, static_cast<wchar_t>(0xd800))) == "\"\xef\xbf\xbd\"");
    std::wstring surrogate;
    surrogate += static_cast<wchar_t>(0xd83d);
    surrogate += static_cast<wchar_t>(0xde00);
    assert(MonitorJson::Quote(surrogate) == "\"\xf0\x9f\x98\x80\"");
}
