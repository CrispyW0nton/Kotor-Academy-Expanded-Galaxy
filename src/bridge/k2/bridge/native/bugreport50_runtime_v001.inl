// BUGREPORT50. Included inside the existing DEVCON anonymous namespace.
namespace bugreport50 {
constexpr size_t BodyLimit = 256 * 1024;
constexpr size_t LogLimit = 48 * 1024;
constexpr DWORD DeadlineMs = 15000;

struct InternetHandle {
    HINTERNET value = nullptr;
    ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
};

struct HttpEvents {
    HANDLE completed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    volatile LONG refs = 1;
    DWORD status = 0, bytes = 0;
    char chunk[4096];
    std::wstring headers;
    std::string body;
    ~HttpEvents() { if (completed) CloseHandle(completed); }
    void release() { if (!InterlockedDecrement(&refs)) delete this; }
};

void CALLBACK http_callback(HINTERNET, DWORD_PTR context, DWORD status, LPVOID, DWORD size) {
    if (!context) return;
    auto& events = *reinterpret_cast<HttpEvents*>(context);
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
        // The last callback releases its reference after asynchronous cancellation.
        events.release();
        return;
    }
    if (status == WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE ||
        status == WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE ||
        status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE ||
        status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) {
        events.status = status;
        events.bytes = size;
        SetEvent(events.completed);
    }
}

bool await_http(BOOL started, HttpEvents& events, DWORD expected, ULONGLONG deadline) {
    if (!started && GetLastError() != ERROR_IO_PENDING) return false;
    const ULONGLONG now = GetTickCount64();
    return now < deadline &&
        WaitForSingleObject(events.completed, static_cast<DWORD>(deadline - now)) == WAIT_OBJECT_0 &&
        events.status == expected;
}

struct Reply {
    unsigned issue = 0;
    DWORD status = 0;
    const char* note = "Network error or 15-second timeout.";
};

Reply send_http(const std::wstring& url, const std::wstring& key, const std::wstring& id,
                const std::string& payload) {
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength =
        parts.dwUserNameLength = parts.dwPasswordLength = DWORD(-1);
    if (url.empty() || key.empty() || key.find_first_not_of(
            L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != std::wstring::npos ||
        !WinHttpCrackUrl(url.c_str(), DWORD(url.size()), 0, &parts) ||
        parts.nScheme != INTERNET_SCHEME_HTTPS || !parts.dwHostNameLength ||
        parts.dwUserNameLength || parts.dwPasswordLength || parts.dwExtraInfoLength || parts.dwUrlPathLength != 7 ||
        std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) != L"/report")
        return {0, 0, "Configure an HTTPS /report URL and report key in kja_bridge.ini."};

    const ULONGLONG deadline = GetTickCount64() + DeadlineMs;
    InternetHandle session{WinHttpOpen(L"KJA Bug Report/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC)};
    if (!session.value || !WinHttpSetTimeouts(session.value, DeadlineMs, DeadlineMs, DeadlineMs, DeadlineMs))
        return {};
    const std::wstring address(parts.lpszHostName, parts.dwHostNameLength);
    InternetHandle connection{WinHttpConnect(session.value, address.c_str(), parts.nPort, 0)};
    if (!connection.value) return {};

    const auto release_events = [](HttpEvents* owned) { owned->release(); };
    std::unique_ptr<HttpEvents, decltype(release_events)> owned(new HttpEvents, release_events);
    auto& events = *owned;
    events.headers = L"Content-Type: application/json\r\nX-KJA-Report-Key: " + key +
        L"\r\nX-KJA-Report-Id: " + id + L"\r\n";
    events.body = payload;
    // Declare the handle after the callback context and buffers so it closes first.
    InternetHandle request{WinHttpOpenRequest(connection.value, L"POST", L"/report", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!request.value || !events.completed) return {};
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD disabled = WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_COOKIES;
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(&events);
    if (!WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)) ||
        !WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
        !WinHttpSetOption(request.value, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)) ||
        WinHttpSetStatusCallback(request.value, http_callback,
            WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
        return {};
    InterlockedIncrement(&events.refs); // WinHTTP owns buffers and context until HANDLE_CLOSING.

    if (!await_http(WinHttpSendRequest(request.value, events.headers.c_str(), DWORD(events.headers.size()),
            events.body.data(), DWORD(events.body.size()), DWORD(events.body.size()), context),
            events, WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE, deadline) ||
        !await_http(WinHttpReceiveResponse(request.value, nullptr), events,
            WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE, deadline))
        return {};
    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
        return {};
    switch (status) {
    case 200: case 201: break;
    case 401: return {0, status, "Report key rejected."};
    case 413: return {0, status, "Report exceeds the server size limit."};
    case 429: return {0, status, "Report limit reached. Try again later."};
    default: return {0, status, "Huyang could not accept the report."};
    }

    std::string response;
    while (response.size() < sizeof(events.chunk)) {
        if (!await_http(WinHttpReadData(request.value, events.chunk, DWORD(sizeof(events.chunk)), nullptr),
                        events, WINHTTP_CALLBACK_STATUS_READ_COMPLETE, deadline))
            return {};
        if (!events.bytes) break;
        response.append(events.chunk, events.bytes);
    }
    static const std::regex issue_reply(R"rx(^\s*\{\s*"issue"\s*:\s*([1-9][0-9]{0,8})\s*,\s*"url"\s*:\s*"https://github\.com/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/issues/\1"\s*\}\s*$)rx");
    std::smatch match;
    if (response.size() >= sizeof(events.chunk) || !std::regex_match(response, match, issue_reply))
        return {0, status, "Huyang returned an invalid receipt."};
    return {static_cast<unsigned>(std::stoul(match[1].str())), status, ""};
}

std::wstring ini_value(const std::wstring& ini, const wchar_t* key, const wchar_t* fallback = L"") {
    wchar_t value[1024]{};
    const auto length = GetPrivateProfileStringW(L"kja", key, fallback, value, DWORD(std::size(value)), ini.c_str());
    return length < std::size(value) - 1 ? std::wstring(value, length) : std::wstring();
}

std::string local_bytes(const wchar_t* value, UINT code_page) {
    char bytes[2048]{};
    return WideCharToMultiByte(code_page, 0, value, -1, bytes, sizeof(bytes), nullptr, nullptr)
        ? std::string(bytes) : std::string();
}

struct Privacy {
    std::string key;
    std::vector<std::string> identities;
    explicit Privacy(const std::wstring& report_key) : key(local_bytes(report_key.c_str(), CP_UTF8)) {
        const auto add = [&](const wchar_t* value) {
            for (UINT page : {UINT(CP_UTF8), UINT(CP_ACP)}) {
                auto alias = local_bytes(value, page);
                if (!alias.empty()) identities.push_back(kja_devcon::lower(alias));
            }
        };
        wchar_t name[512]{};
        DWORD size = DWORD(std::size(name));
        if (GetUserNameW(name, &size)) add(name);
        for (auto type : {ComputerNameNetBIOS, ComputerNameDnsHostname, ComputerNameDnsFullyQualified}) {
            size = DWORD(std::size(name));
            if (GetComputerNameExW(type, name, &size)) add(name);
        }
        for (const auto* var : {L"USERNAME", L"USERDOMAIN", L"USERDNSDOMAIN"}) {
            size = GetEnvironmentVariableW(var, name, DWORD(std::size(name)));
            if (size && size < std::size(name)) add(name);
        }
    }

    static bool private_word(unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    }

    std::string line(std::string text) const {
        static const auto flags = std::regex::ECMAScript | std::regex::icase | std::regex::optimize;
        static const std::regex profile(R"rx((?:[A-Z]:[\\/]|\\\\[^\\/\s]+[\\/])(?:users|documents and settings)[\\/][^"\r\n<>|,;\])]+)rx", flags);
        static const std::regex path_pattern(R"rx((?:\b[A-Z]:[\\/]|\\\\[^\\/\s]+[\\/])[^"\r\n<>|,;\])]+)rx", flags);
        static const std::regex email(R"rx([A-Z0-9.!#$%&'*+/=?^_{}|~-]+@[A-Z0-9-]+(?:\.[A-Z0-9-]+)+)rx", flags);
        static const std::regex named(R"rx(\b(?:user(?:[_ -]?name)?|computername|machine[_ -]?name|hostname)\s*[:=]\s*(?:"[^"]*"|'[^']*'|[\w.\\$-]+))rx", flags);
        static const std::regex tokens(
            R"rx(\b(?:gh[pousr]_[a-z0-9_]{15,}|github_pat_[a-z0-9_]{15,}|(?:sk-|xox[baprs]-)[a-z0-9_-]{15,}|AKIA[A-Z0-9]{16}|eyJ[a-z0-9_-]+\.[a-z0-9_-]+\.[a-z0-9_-]+|[MN][a-z0-9_-]{19,}\.[a-z0-9_-]{6,}\.[a-z0-9_-]{20,})\b|\b(?:bearer|basic)\s+[a-z0-9/=+._-]{8,}|\b(?:x-kja-report-key|api[_ -]?key|[\w-]*(?:token|secret|password|passwd|report[_-]?key))\s*[:=]\s*(?:"[^"]*"|'[^']*'|[^\s,;]+))rx",
            flags);
        if (!key.empty()) {
            for (size_t at = 0; (at = text.find(key, at)) != text.npos; at += 10)
                text.replace(at, key.size(), "[redacted]");
        }
        text = std::regex_replace(text, profile, "%USERPROFILE%");
        text = std::regex_replace(text, path_pattern, "[redacted path]");
        text = std::regex_replace(text, email, "[redacted email]");
        text = std::regex_replace(text, named, "[redacted identity]");
        text = std::regex_replace(text, tokens, "[redacted token]");
        for (const auto& alias : identities) {
            auto lowered = kja_devcon::lower(text);
            for (size_t at = 0; (at = lowered.find(alias, at)) != lowered.npos;) {
                const size_t end = at + alias.size();
                if ((at && private_word(lowered[at - 1])) ||
                    (end < lowered.size() && private_word(lowered[end]))) {
                    at = end;
                    continue;
                }
                text.replace(at, alias.size(), "[redacted]");
                lowered.replace(at, alias.size(), "[redacted]");
                at += 10;
            }
        }
        for (char& c : text)
            if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126) c = ' ';
        return text;
    }

    std::string lines(const std::string& block, size_t limit, bool keep_tail = false) const {
        std::string result;
        size_t start = 0;
        while (start < block.size()) {
            const size_t stop = block.find('\n', start);
            const size_t end = stop == block.npos ? block.size() : stop;
            size_t len = end - start;
            if (len && block[start + len - 1] == '\r') --len;
            result += len <= 4000 ? line(block.substr(start, len)) : "[oversized line omitted]";
            if (stop == block.npos) break;
            result += '\n';
            start = stop + 1;
        }
        if (result.size() > limit) {
            if (keep_tail) {
                const size_t first = result.find('\n', result.size() - limit + 32);
                result = "[earlier log omitted]\n" + (first == result.npos ? std::string() : result.substr(first + 1));
            } else {
                result.resize(limit);
            }
        }
        return result;
    }
};

std::string json_field(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '\n') out += "\\n";
        else {
            if (c == '\\' || c == '"') out += '\\';
            out += c;
        }
    }
    return out + '"';
}

enum class Operation { Preview, Saved, Send };
struct Job {
    Operation op = Operation::Preview;
    std::wstring ini, queue, game, log_file, id;
    std::string description, module, area, position = "null", campaign, client, body, note;
    unsigned issue = 0;
    bool persisted = false;
};

bool read_small(const std::wstring& file, std::string& out, DWORD cap) {
    HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok = GetFileInformationByHandle(handle, &info) && !info.nFileSizeHigh &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
        info.nFileSizeLow > 0 && info.nFileSizeLow <= cap;
    DWORD got = 0;
    if (ok) {
        out.resize(info.nFileSizeLow);
        ok = ReadFile(handle, out.data(), info.nFileSizeLow, &got, nullptr) && got == info.nFileSizeLow;
    }
    CloseHandle(handle);
    if (!ok) out.clear();
    return ok;
}

std::string release_version(const Job& job) {
    static const std::regex version(R"rx("(?:version|tag|tag_name)"\s*:\s*"([vV]?[0-9][0-9A-Za-z.+_-]{0,62})")rx");
    std::string file;
    std::smatch match;
    for (const auto& root : {job.game, job.queue.substr(0, job.queue.find_last_of(L'\\'))}) {
        if (read_small(root + L"\\release.json", file, 32768) && std::regex_search(file, match, version))
            return match[1].str();
    }
    return local_bytes(ini_value(job.ini, L"bugreport_version", L"0.2.0").c_str(), CP_UTF8);
}

bool real_queue(const std::wstring& queue, bool create) {
    if (create && !CreateDirectoryW(queue.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    const DWORD attrs = GetFileAttributesW(queue.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) &&
        !(attrs & FILE_ATTRIBUTE_REPARSE_POINT);
}

std::wstring new_id() {
    UCHAR random[16];
    if (BCryptGenRandom(nullptr, random, sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) return {};
    std::wstring id;
    for (const auto c : random) {
        id += L"0123456789abcdef"[c >> 4];
        id += L"0123456789abcdef"[c & 15];
    }
    return id;
}

bool persist(const std::wstring& file, const std::string& body) {
    const auto staging = file + L".tmp";
    HANDLE h = CreateFileW(staging.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(h, body.data(), DWORD(body.size()), &written, nullptr) &&
        written == body.size() && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok && MoveFileExW(staging.c_str(), file.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(staging.c_str());
    return false;
}

void load_saved(Job& job) {
    if (!real_queue(job.queue, false)) {
        job.note = "No saved reports.";
        return;
    }
    WIN32_FIND_DATAW entry{};
    HANDLE find = FindFirstFileW((job.queue + L"\\*.json").c_str(), &entry);
    if (find == INVALID_HANDLE_VALUE) {
        job.note = "No saved reports.";
        return;
    }
    std::wstring name;
    FILETIME oldest{};
    do {
        const std::wstring candidate(entry.cFileName);
        if (candidate.size() != 37 || candidate.compare(32, 5, L".json") ||
            candidate.find_first_not_of(L"0123456789abcdef", 0) != 32 ||
            (entry.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) continue;
        if (name.empty() || CompareFileTime(&entry.ftCreationTime, &oldest) < 0) {
            name = candidate;
            oldest = entry.ftCreationTime;
        }
    } while (FindNextFileW(find, &entry));
    FindClose(find);
    if (name.empty()) job.note = "No saved reports.";
    else if (read_small(job.queue + L"\\" + name, job.body, DWORD(BodyLimit)) &&
        std::all_of(job.body.begin(), job.body.end(), [](unsigned char c) { return c == '\n' || (c >= 32 && c <= 126); }))
        job.id = name.substr(0, 32);
    else {
        job.body.clear();
        job.note = "The oldest saved report is unreadable.";
    }
}

void build_preview(Job& job, const std::wstring& key) {
    const Privacy redact(key);
    auto log_lines = devcon_tail(job.log_file, 200, DWORD(LogLimit));
    // A capped tail can begin partway through a path or token. Drop that first line.
    const size_t first = log_lines.find('\n');
    if (log_lines.size() >= LogLimit && first != log_lines.npos) log_lines.erase(0, first + 1);
    const std::string description = redact.lines(job.description, 4000);
    if (description.find_first_not_of(" \n") == description.npos ||
        description.find_last_not_of(" \n") - description.find_first_not_of(" \n") + 1 < 10) {
        job.note = "Enter at least 10 characters after privacy filtering.";
        return;
    }
    job.body = "{\n  \"version\": " + json_field(redact.line(release_version(job)).substr(0, 128)) +
        ",\n  \"campaign\": " + json_field(job.campaign) +
        ",\n  \"module\": " + json_field(redact.line(job.module)) +
        ",\n  \"area\": " + json_field(redact.line(job.area)) +
        ",\n  \"position\": " + job.position +
        ",\n  \"description\": " + json_field(description) +
        ",\n  \"log_excerpt\": " + json_field(redact.lines(log_lines, LogLimit, true)) +
        ",\n  \"client\": " + json_field(job.client) + "\n}";
}

DWORD WINAPI worker(void* parameter) {
    auto& job = *static_cast<Job*>(parameter);
    try {
        if (job.op == Operation::Saved) load_saved(job);
        else {
            const auto key = ini_value(job.ini, L"bugreport_key");
            if (job.op == Operation::Preview) build_preview(job, key);
            else {
                const bool fresh = job.id.empty();
                if (fresh) job.id = new_id();
                const auto file = job.queue + L"\\" + job.id + L".json";
                if (job.id.empty() || !real_queue(job.queue, fresh) || job.body.empty() ||
                    job.body.size() > BodyLimit || (fresh && !persist(file, job.body))) {
                    job.note = "Could not save the report to patches/bug_reports. Nothing was sent.";
                    return 0;
                }
                job.persisted = true;
                const auto reply = send_http(ini_value(job.ini, L"bugreport_url"), key, job.id, job.body);
                job.issue = reply.issue;
                if (job.issue) {
                    if (!DeleteFileW(file.c_str())) job.note = "The delivered local copy could not be removed.";
                } else {
                    job.note = reply.note;
                    if (reply.status) job.note += " (HTTP " + std::to_string(reply.status) + ")";
                    job.note += " Report saved locally.";
                }
            }
        }
    } catch (...) {
        job.body.clear();
        job.note = "Report processing failed. Check Saved reports if you selected Send.";
    }
    return 0;
}

enum class Action { None, Open, Preview, Saved, Send, Edit, Cancel };
struct Hit { kja_console02::Rect rect{}; Action action = Action::None; };
std::array<Hit, 4> hits{};
unsigned hit_count = 0;
float width = 0, height = 0, mouse_x = -1, mouse_y = -1;
bool panel = false, discard = false;
Action requested = Action::None;
std::string draft, body, status;
std::wstring saved_id;
size_t caret = 0, scroll = 0;
size_t preview_columns = 0;
std::vector<std::string> preview_lines;
std::unique_ptr<Job> running;
HANDLE thread = nullptr;

bool active() { return panel; }

void close_panel() {
    panel = false;
    discard = true;
    requested = Action::None;
    hit_count = 0;
    draft.clear();
    body.clear();
    saved_id.clear();
    status.clear();
    caret = scroll = 0;
    preview_columns = 0;
    preview_lines.clear();
}

void open_panel() {
    if (panel) return;
    panel = true;
    hit_count = 0;
}

bool command(const std::string& input) {
    const auto parsed = kja_devcon::parse(input);
    if (parsed.words.empty() || kja_devcon::lower(parsed.words.front()) != "bugreport") return false;
    if (!parsed.error.empty() || parsed.words.size() != 1) devcon_print("Usage: bugreport");
    else open_panel();
    return true;
}

void add_char(char c) {
    if (draft.size() < 4000) draft.insert(caret++, 1, c);
}

void paste() {
    if (!OpenClipboard(nullptr)) return;
    HANDLE clipboard = GetClipboardData(CF_UNICODETEXT);
    const auto* typed = clipboard ? static_cast<const wchar_t*>(GlobalLock(clipboard)) : nullptr;
    if (typed) {
        const size_t capacity = GlobalSize(clipboard) / sizeof(*typed);
        for (size_t i = 0; i < capacity && typed[i] && draft.size() < 4000; ++i) {
            if (typed[i] == L'\n') add_char('\n');
            else if (typed[i] >= 32 && typed[i] <= 126) add_char(char(typed[i]));
        }
        GlobalUnlock(clipboard);
    }
    CloseClipboard();
}

bool message(UINT m, WPARAM w, LPARAM l) {
    if (!InterlockedCompareExchange(&devcon_open, 0, 0)) return false;
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN) {
        auto hwnd = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        RECT client{};
        if (hwnd && GetClientRect(hwnd, &client) && client.right > 0 && client.bottom > 0) {
            mouse_x = float(static_cast<short>(LOWORD(l))) * width / client.right;
            mouse_y = height - float(static_cast<short>(HIWORD(l))) * height / client.bottom;
            if (m == WM_LBUTTONDOWN) {
                for (unsigned i = 0; i < hit_count; ++i) {
                    if (hits[i].rect.hit(mouse_x, mouse_y)) {
                        requested = hits[i].action;
                        return true;
                    }
                }
            }
        }
    }
    if (!panel) return false;
    const bool review = !body.empty();
    if (m == WM_CHAR) {
        if (!review && !thread && !(GetKeyState(VK_CONTROL) & 0x8000)) {
            if (w == '\r') add_char('\n');
            else if (w >= 32 && w <= 126) add_char(char(w));
        }
        return true;
    }
    if (m == WM_KEYDOWN) {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (w == VK_ESCAPE) requested = Action::Cancel;
        else if (!thread && ctrl && w == VK_RETURN) requested = review ? Action::Send : Action::Preview;
        else if (!thread && !review && ctrl && w == 'O') requested = Action::Saved;
        else if (review && (w == VK_PRIOR || w == VK_UP)) {
            const size_t step = w == VK_PRIOR ? 8 : 1;
            scroll = scroll > step ? scroll - step : 0;
        } else if (review && (w == VK_NEXT || w == VK_DOWN)) scroll += w == VK_NEXT ? 8 : 1;
        else if (review && w == VK_HOME) scroll = 0;
        else if (review && w == VK_END) scroll = BodyLimit;
        else if (!review && !thread) {
            if (ctrl && w == 'V') paste();
            else if (w == VK_LEFT && caret) --caret;
            else if (w == VK_RIGHT && caret < draft.size()) ++caret;
            else if (w == VK_HOME) caret = 0;
            else if (w == VK_END) caret = draft.size();
            else if (w == VK_BACK && caret) draft.erase(--caret, 1);
            else if (w == VK_DELETE && caret < draft.size()) draft.erase(caret, 1);
        }
        return true;
    }
    if (review && m == WM_MOUSEWHEEL) {
        if (GET_WHEEL_DELTA_WPARAM(w) > 0) scroll = scroll > 3 ? scroll - 3 : 0;
        else scroll += 3;
    }
    return (m >= WM_KEYFIRST && m <= WM_KEYLAST) ||
        (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT;
}

void start(Operation op) {
    if (thread) return;
    auto job = std::make_unique<Job>();
    job->op = op;
    job->game = devcon_game;
    wchar_t ini[MAX_PATH]{}, log_file[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    path(log_file, L"kja_bridge.log");
    job->ini = ini;
    job->log_file = log_file;
    job->queue = std::wstring(directory) + L"\\bug_reports";
    if (op == Operation::Preview) {
        devcon_native::Position pose{};
        if (devcon_native::position(pose)) {
            char resref[17]{};
            job->module = pose.module;
            if (devcon_v2_code_qualified() && devcon_native::area_resref(pose, resref))
                job->area = resref;
            // Use locale-independent JSON numbers even if the game changes the CRT locale.
            std::ostringstream coordinates;
            coordinates.imbue(std::locale::classic());
            coordinates.precision(9);
            coordinates << '[' << pose.point.x << ',' << pose.point.y << ',' << pose.point.z << ']';
            job->position = coordinates.str();
        }
        job->campaign = peer05_worker.paths.k1_campaign ? "k1" : "k2";
        job->client = control.active ? "KJA (JKA mode)" : "KJA (Classic mode)";
        job->description = draft;
    } else if (op == Operation::Send) {
        job->id = saved_id;
        job->body = body;
    }
    discard = false;
    thread = CreateThread(nullptr, 0, worker, job.get(), 0, nullptr);
    if (thread) {
        running = std::move(job);
        status = op == Operation::Send ? "Sending report..." : "Preparing preview...";
    } else status = "Could not start the report worker.";
}

void tick() {
    if (thread && WaitForSingleObject(thread, 0) == WAIT_OBJECT_0) {
        CloseHandle(thread);
        thread = nullptr;
        auto finished = std::move(running);
        if (finished->op == Operation::Send) {
            std::string result = finished->issue ? "Report sent: issue #" + std::to_string(finished->issue) : "Report error.";
            if (!finished->note.empty()) result += " " + finished->note;
            devcon_print("BUGREPORT50 " + result);
            if (!discard) {
                status = result;
                if (finished->issue) {
                    body.clear();
                    saved_id.clear();
                    draft.clear();
                    caret = scroll = preview_columns = 0;
                    preview_lines.clear();
                } else if (finished->persisted) saved_id = std::move(finished->id);
            }
        } else if (!discard) {
            body = std::move(finished->body);
            saved_id = std::move(finished->id);
            status = std::move(finished->note);
            scroll = preview_columns = 0;
        }
    }
    const Action action = requested;
    requested = Action::None;
    if (action == Action::Open) open_panel();
    else if (action == Action::Cancel) close_panel();
    else if (panel && !thread) {
        if (action == Action::Saved) start(Operation::Saved);
        else if (action == Action::Preview && body.empty()) start(Operation::Preview);
        else if (action == Action::Send && !body.empty()) start(Operation::Send);
        else if (action == Action::Edit) {
            body.clear();
            saved_id.clear();
            status.clear();
            preview_columns = 0;
            preview_lines.clear();
        }
    }
}

void button(unsigned label, const char* text, const kja_console02::Rect& r, Action action) {
    const bool hot = action != Action::None && r.hit(mouse_x, mouse_y);
    console02_rect(r, hot ? .19f : .077f, hot ? .34f : .17f, hot ? .43f : .22f);
    console02_text(label, text, r.x + 6, r.y + r.h / 2, 12, r.w - 12);
    if (action != Action::None && hit_count < hits.size()) hits[hit_count++] = {r, action};
}

void draw_button(float w, float h) {
    width = w;
    height = h;
    hit_count = 0;
    button(127, "Report bug", {w - 112, h - 39, 97, 22}, Action::Open);
}

void draw(float w, float h) {
    width = w;
    height = h;
    hit_count = 0;
    const bool review = !body.empty();
    const float panel_w = std::min(w - 28.f, 920.f), left = (w - panel_w) * .5f;
    const float top = h - 14.f, bottom = std::max(12.f, top - 550.f);
    console02_rect({left, bottom, panel_w, top - bottom}, .025f, .04f, .06f, .98f);
    console02_text(80, review ? "Review report payload" : "Report bug", left + 10, top - 16, 16, panel_w - 20);
    const std::string hint = review ? "Review the full JSON. PgUp/PgDn scroll. Ctrl+Enter sends." :
        "Describe the bug. Ctrl+Enter previews. Ctrl+O opens saved reports.";
    console02_text(81, hint, left + 10, top - 36, 12, panel_w - 20);
    const float text_top = top - 49, text_bottom = bottom + 57;
    console02_rect({left + 8, text_bottom, panel_w - 16, text_top - text_bottom}, .04f, .065f, .09f);
    const size_t columns = size_t(std::clamp((panel_w - 30) / 8.f, 20.f, 112.f));
    const size_t rows = size_t(std::clamp((text_top - text_bottom - 5) / 14.f, 1.f, 26.f));
    std::vector<std::string> edit_lines;
    auto& lines = review ? preview_lines : edit_lines;
    const auto& source = review ? body : draft;
    size_t cursor_row = 0;
    if (!review || preview_columns != columns) {
        size_t at = 0;
        lines.clear();
        do {
            const auto end = source.find('\n', at);
            const size_t stop = end == source.npos ? source.size() : end;
            do {
                const size_t len = std::min(columns, stop - at);
                auto line = source.substr(at, len);
                if (!review && caret >= at && (caret < at + len || (at + len == stop && caret == stop))) {
                    cursor_row = lines.size();
                    line.insert(caret - at, "|");
                }
                lines.push_back(std::move(line));
                at += len;
            } while (at < stop);
            at = end == source.npos ? end : end + 1;
        } while (at != source.npos);
        if (review) preview_columns = columns;
    }
    const size_t max_scroll = lines.size() > rows ? lines.size() - rows : 0;
    const size_t start_row = review ? (scroll = std::min(max_scroll, scroll)) :
        (cursor_row >= rows ? cursor_row - rows + 1 : 0);
    for (size_t i = 0; i < rows && start_row + i < lines.size(); ++i)
        console02_text(unsigned(82 + i), lines[start_row + i], left + 14,
                       text_top - 8 - 14 * float(i), 12, panel_w - 28);
    std::string footer = status.empty() ? (review ?
        "Rows " + std::to_string(start_row + 1) + "-" + std::to_string(std::min(start_row + rows, lines.size())) +
        " of " + std::to_string(lines.size()) + " | Posted to GitHub" :
        std::to_string(draft.size()) + " / 4000 characters") : status;
    console02_text(109, footer, left + 10, bottom + 43, 12, panel_w - 20);
    const auto if_ready = [](Action action) { return thread ? Action::None : action; };
    button(110, review ? "Send" : "Preview", {left + 9, bottom + 9, 67, 25},
           if_ready(review ? Action::Send : Action::Preview));
    if (!review || saved_id.empty())
        button(111, review ? "Edit" : "Send saved reports", {left + 84, bottom + 9, 123, 25},
               if_ready(review ? Action::Edit : Action::Saved));
    button(112, thread && running->op == Operation::Send ? "Close" : "Cancel",
           {left + panel_w - 72, bottom + 9, 63, 25}, Action::Cancel);
    if (mouse_x >= 0 && mouse_y >= 0) {
        console02_rect({mouse_x - 5, mouse_y - 1, 11, 2}, 1, 1, 1);
        console02_rect({mouse_x - 1, mouse_y - 5, 2, 11}, 1, 1, 1);
    }
}
} // namespace bugreport50
