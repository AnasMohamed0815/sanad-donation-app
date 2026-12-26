// Rest.h - small Supabase helper (PostgREST, RPC, Auth, Storage) on top of Http.h. Blocking: call from worker threads.
#pragma once
#include <cwctype>
#include <string>
#include <vector>
#include "AppCore.h"
#include "Http.h"
#include "Json.h"

struct ApiResult {
    bool ok = false;
    DWORD status = 0;
    std::wstring error;
    std::vector<JsonRow> rows;
    std::wstring raw;                 // whole body (only filled by AuthCall)
};

std::wstring UrlEnc(const std::wstring& w);
std::string  ToUtf8(const std::wstring& w);
std::string  JStr(const std::wstring& w);                 // JSON string literal (quoted + escaped)
inline std::string JBool(bool b) { return b ? "true" : "false"; }

ApiResult RestGet(const Session& s, const std::wstring& pathQuery, int limit = 0);     // "table?select=..."
ApiResult RestSend(const Session& s, const std::wstring& method, const std::wstring& pathQuery, const std::string& json);
ApiResult RpcCall(const Session& s, const std::wstring& fn, const std::string& json = "{}");
ApiResult AuthCall(const std::wstring& method, const std::wstring& path, const std::string& json, const std::wstring& token = L"");
ApiResult StorageUpload(const Session& s, const std::wstring& objectPath, const std::string& bytes, const std::wstring& mime);
