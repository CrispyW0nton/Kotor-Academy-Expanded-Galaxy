// Included inside the existing DEVCON anonymous namespace.
namespace bugreport50 {
constexpr size_t BodyLimit = 256 * 1024;
constexpr size_t LogLimit = 48 * 1024;
constexpr DWORD DeadlineMs = 15000;
// The upload has its own worker-side deadline.
constexpr DWORD SaveDeadlineMs = 165000;
constexpr DWORD SaveLimit = 8 * 1024 * 1024;
constexpr char BridgeBuild[] = __DATE__ " " __TIME__;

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

struct ReportOrigin {
    std::wstring host;
    INTERNET_PORT port = 0;
};

ReportOrigin report_origin(const std::wstring& url) {
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength =
        parts.dwUserNameLength = parts.dwPasswordLength = DWORD(-1);
    if (url.empty() || !WinHttpCrackUrl(url.c_str(), DWORD(url.size()), 0, &parts) ||
        parts.nScheme != INTERNET_SCHEME_HTTPS || !parts.dwHostNameLength ||
        parts.dwUserNameLength || parts.dwPasswordLength || parts.dwExtraInfoLength || parts.dwUrlPathLength != 7 ||
        std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) != L"/report")
        return {};
    return {std::wstring(parts.lpszHostName, parts.dwHostNameLength), parts.nPort};
}

struct HttpReply {
    DWORD status = 0;
    std::string body;
};

HttpReply post_http(const ReportOrigin& origin, const wchar_t* endpoint, std::wstring headers,
                    std::string payload, DWORD budget_ms, bool read_refusal = false) {
    const ULONGLONG deadline = GetTickCount64() + budget_ms;
    InternetHandle session{WinHttpOpen(L"KJA Bug Report/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC)};
    if (!session.value || !WinHttpSetTimeouts(session.value, budget_ms, budget_ms, budget_ms, budget_ms))
        return {};
    InternetHandle connection{WinHttpConnect(session.value, origin.host.c_str(), origin.port, 0)};
    if (!connection.value) return {};

    const auto release_events = [](HttpEvents* owned) { owned->release(); };
    std::unique_ptr<HttpEvents, decltype(release_events)> owned(new HttpEvents, release_events);
    auto& events = *owned;
    events.headers = std::move(headers);
    events.body = std::move(payload);
    // Declare the handle after the callback context and buffers so it closes first.
    InternetHandle request{WinHttpOpenRequest(connection.value, L"POST", endpoint, nullptr,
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
    if (!read_refusal && status != 200 && status != 201) return {status, {}};
    std::string response;
    while (response.size() < sizeof(events.chunk)) {
        if (!await_http(WinHttpReadData(request.value, events.chunk, DWORD(sizeof(events.chunk)), nullptr),
                        events, WINHTTP_CALLBACK_STATUS_READ_COMPLETE, deadline))
            return {status, {}};
        if (!events.bytes) return {status, std::move(response)};
        response.append(events.chunk, events.bytes);
    }
    return {status, {}};
}

struct SaveOffer {
    bool present = false;
    std::wstring token;
    DWORD cap = 0;
};

struct Reply {
    unsigned issue = 0;
    DWORD status = 0;
    const char* note = "Network error or 15-second timeout.";
    SaveOffer save;
};

Reply send_http(const ReportOrigin& origin, const std::wstring& key, const std::wstring& id,
                const std::string& payload, bool want_save) {
    if (origin.host.empty() || key.empty() || key.find_first_not_of(
            L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != std::wstring::npos)
        return {0, 0, "Configure an HTTPS /report URL and report key in kja_bridge.ini."};
    auto headers = L"Content-Type: application/json\r\nX-KJA-Report-Key: " + key +
        L"\r\nX-KJA-Report-Id: " + id + L"\r\n";
    if (want_save) headers += L"X-KJA-Save-Upload: 1\r\n";
    const auto response = post_http(origin, L"/report", std::move(headers), payload, DeadlineMs);
    const auto status = response.status;
    switch (status) {
    case 0: return {};
    case 200: case 201: break;
    case 401: return {0, status, "Report key rejected."};
    case 413: return {0, status, "Report exceeds the server size limit."};
    case 429: return {0, status, "Report limit reached. Try again later."};
    default: return {0, status, "Huyang could not accept the report."};
    }
    // The bot serializes issue and URL first. Validate their binding independently
    // of the optional grant so a bad grant cannot turn acceptance into a report retry.
    static const std::regex issue_reply(R"rx(^\s*\{\s*"issue"\s*:\s*([1-9][0-9]{0,8})\s*,\s*"url"\s*:\s*"https://github\.com/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/issues/\1"\s*(?:,\s*"save_upload"\s*:\s*([\s\S]*))?\}\s*$)rx");
    std::smatch match;
    if (!std::regex_match(response.body, match, issue_reply))
        return {0, status, "Huyang returned an invalid receipt."};
    Reply reply{static_cast<unsigned>(std::stoul(match[1].str())), status, ""};
    if (want_save && status == 201 && match[2].matched) {
        reply.save.present = true;
        try {
            // Exact grant key order from SaveUploads.offer, including the literal route.
            static const std::regex grant(R"rx(^\s*\{\s*"token"\s*:\s*"([A-Za-z0-9_-]{32})"\s*,\s*"path"\s*:\s*"/report/save"\s*,\s*"max_bytes"\s*:\s*([1-9][0-9]*)\s*\}\s*$)rx");
            std::match_results<std::string::const_iterator> fields;
            if (std::regex_match(match[2].first, match[2].second, fields, grant)) {
                DWORD cap = 0;
                for (auto digit = fields[2].first; digit != fields[2].second; ++digit)
                    cap = std::min(SaveLimit, cap * 10 + DWORD(*digit - '0'));
                reply.save.token.assign(fields[1].first, fields[1].second);
                reply.save.cap = cap;
            }
        } catch (...) {
            // The report receipt already succeeded. An unparseable grant disables only the upload.
        }
    }
    return reply;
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

struct SaveHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~SaveHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    SaveHandle() = default;
    SaveHandle(const SaveHandle&) = delete;
    SaveHandle& operator=(const SaveHandle&) = delete;
};

struct SaveSearch {
    HANDLE value;
    ~SaveSearch() { if (value != INVALID_HANDLE_VALUE) FindClose(value); }
};

// These are the ordinary slot files in both campaign installs. The first two are
// required by the bot. A fixed list keeps unrelated files out of private uploads.
struct SaveMember { const wchar_t* leaf; const char* zip_name; bool required; };
constexpr SaveMember SaveMembers[] = {
    {L"savenfo.res", "savenfo.res", true},
    {L"SAVEGAME.sav", "SAVEGAME.sav", true},
    {L"GLOBALVARS.res", "GLOBALVARS.res", false},
    {L"PARTYTABLE.res", "PARTYTABLE.res", false},
    {L"Screen.tga", "Screen.tga", false},
};

struct SaveFile {
    bool present = false;
    BY_HANDLE_FILE_INFORMATION info{};
};

struct SaveSlot {
    std::wstring folder;
    FILETIME updated{};
    std::array<SaveFile, std::size(SaveMembers)> files{};
};

bool open_save_directory(const std::wstring& path, SaveHandle& directory_handle) {
    // Deny rename/delete while resolving its children and refuse junctions/symlinks.
    directory_handle.value = CreateFileW(path.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    BY_HANDLE_FILE_INFORMATION info{};
    return directory_handle.value != INVALID_HANDLE_VALUE &&
        GetFileInformationByHandle(directory_handle.value, &info) &&
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
}

bool open_save_member(const std::wstring& folder, const SaveMember& member,
                      bool reading, SaveHandle& handle, SaveFile& file) {
    handle.value = CreateFileW((folder + L"\\" + member.leaf).c_str(),
        reading ? GENERIC_READ : FILE_READ_ATTRIBUTES,
        reading ? FILE_SHARE_READ : FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle.value == INVALID_HANDLE_VALUE)
        return !member.required && GetLastError() == ERROR_FILE_NOT_FOUND;
    auto& info = file.info;
    if (!GetFileInformationByHandle(handle.value, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info.nNumberOfLinks != 1) return false;
    file.present = true;
    return !member.required || info.nFileSizeHigh || info.nFileSizeLow >= 8;
}

bool snapshot_save_slot(const std::wstring& root, SaveSlot& slot) {
    const auto folder = root + L"\\" + slot.folder;
    SaveHandle folder_handle;
    if (!open_save_directory(folder, folder_handle)) return false;
    for (size_t i = 0; i < slot.files.size(); ++i) {
        SaveHandle handle;
        auto& file = slot.files[i];
        if (!open_save_member(folder, SaveMembers[i], false, handle, file)) return false;
        if (SaveMembers[i].required && CompareFileTime(&file.info.ftLastWriteTime, &slot.updated) > 0)
            slot.updated = file.info.ftLastWriteTime;
    }
    return true;
}

std::vector<SaveSlot> newest_saves(const std::wstring& game) {
    if (game.empty()) return {};
    const auto root = game + L"\\saves";
    SaveHandle root_handle;
    if (!open_save_directory(root, root_handle)) return {};
    WIN32_FIND_DATAW entry{};
    SaveSearch search{FindFirstFileW((root + L"\\*").c_str(), &entry)};
    if (search.value == INVALID_HANDLE_VALUE) return {};
    const auto newer = [](const SaveSlot& a, const SaveSlot& b) {
        const auto order = CompareFileTime(&a.updated, &b.updated);
        return order ? order > 0 : a.folder < b.folder;
    };
    std::vector<SaveSlot> best;
    do {
        if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        SaveSlot slot;
        slot.folder = entry.cFileName;
        if (slot.folder == L"." || slot.folder == L".." ||
            slot.folder.find_first_of(L"\\/:") != std::wstring::npos || !snapshot_save_slot(root, slot))
            continue;
        auto where = std::lower_bound(best.begin(), best.end(), slot, newer);
        if (best.size() == 3 && where == best.end()) continue;
        best.insert(where, std::move(slot));
        if (best.size() > 3) best.pop_back();
    } while (FindNextFileW(search.value, &entry));
    if (GetLastError() != ERROR_NO_MORE_FILES) return {};
    return best;
}

bool same_save_file(const SaveFile& a, const SaveFile& b) {
    if (a.present != b.present) return false;
    if (!a.present) return true;
    const auto& x = a.info;
    const auto& y = b.info;
    return x.dwVolumeSerialNumber == y.dwVolumeSerialNumber &&
        x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow &&
        x.nFileSizeHigh == y.nFileSizeHigh && x.nFileSizeLow == y.nFileSizeLow &&
        CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime) == 0;
}

void zip_number(std::string& out, uint32_t value, unsigned bytes = 2) {
    for (unsigned byte = 0; byte < bytes; ++byte) {
        out.push_back(static_cast<char>(value & 0xff));
        value >>= 8;
    }
}

uint32_t zip_crc(const char* bytes, size_t size) {
    static const auto table = [] {
        std::array<uint32_t, 256> result{};
        for (uint32_t entry = 0; entry < result.size(); ++entry) {
            uint32_t value = entry;
            for (unsigned bit = 0; bit < 8; ++bit)
                value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0);
            result[entry] = value;
        }
        return result;
    }();
    uint32_t crc = 0xffffffffu;
    for (size_t at = 0; at < size; ++at)
        crc = table[(crc ^ static_cast<unsigned char>(bytes[at])) & 0xff] ^ (crc >> 8);
    return crc ^ 0xffffffffu;
}

bool required_save_signature(size_t index, const char* bytes) {
    if (!SaveMembers[index].required) return true;
    const std::string_view signature(bytes, 8);
    if (index == 0) return signature == "NFO V3.2" || signature == "GFF V3.2";
    return signature == "ERF V1.0" || signature == "MOD V1.0" ||
        signature == "SAV V1.0" || signature == "HAK V1.0";
}

struct SaveResult {
    const char* reason = nullptr;
    const char* note = "";
    DWORD status = 0;
};

// The save ZIP is Deflate-packed (RFC 1951: fixed Huffman code, greedy LZ77 over a 32 KiB window).
// bot's 8 MiB body cap. Over the cap the ZIP is rebuilt with savenfo.res + SAVEGAME.sav only before refusing.

struct DeflateBits {
    std::string out;
    uint32_t acc = 0;
    unsigned count = 0;
    void put(uint32_t value, unsigned bits) { // extra bits and header fields: least-significant bit first
        acc |= value << count;
        count += bits;
        while (count >= 8) { out.push_back(static_cast<char>(acc & 0xff)); acc >>= 8; count -= 8; }
    }
    void code(uint32_t value, unsigned bits) { // Huffman codes: most-significant bit first
        uint32_t reversed = 0;
        for (unsigned bit = 0; bit < bits; ++bit) reversed |= ((value >> bit) & 1u) << (bits - 1 - bit);
        put(reversed, bits);
    }
    void finish() { if (count) out.push_back(static_cast<char>(acc & 0xff)); acc = 0; count = 0; }
};

void deflate_symbol(DeflateBits& bits, unsigned symbol) {
    if (symbol < 144) bits.code(0x30 + symbol, 8);
    else if (symbol < 256) bits.code(0x190 + symbol - 144, 9);
    else if (symbol < 280) bits.code(symbol - 256, 7);
    else bits.code(0xc0 + symbol - 280, 8);
}

void deflate_match(DeflateBits& bits, unsigned length, unsigned distance) {
    static constexpr unsigned short LengthBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr unsigned char LengthExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr unsigned short DistanceBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static constexpr unsigned char DistanceExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    unsigned l = 28;
    while (LengthBase[l] > length) --l;
    deflate_symbol(bits, 257 + l);
    if (LengthExtra[l]) bits.put(length - LengthBase[l], LengthExtra[l]);
    unsigned d = 29;
    while (DistanceBase[d] > distance) --d;
    bits.code(d, 5);
    if (DistanceExtra[d]) bits.put(distance - DistanceBase[d], DistanceExtra[d]);
}

std::string zip_deflate(const unsigned char* p, size_t size) {
    static constexpr size_t Window = 32768, MaxMatch = 258, MinMatch = 3; // static: usable in the lambdas without capture
    static constexpr unsigned HashBits = 15, MaxChain = 48;
    std::vector<int32_t> head(size_t(1) << HashBits, -1), prev(Window, -1);
    DeflateBits bits;
    bits.out.reserve(size / 3 + 64);
    bits.put(1, 1); // final block
    bits.put(1, 2); // fixed Huffman code
    const auto hash = [p](size_t at) {
        return ((uint32_t(p[at]) << 10) ^ (uint32_t(p[at + 1]) << 5) ^ uint32_t(p[at + 2])) & ((1u << HashBits) - 1);
    };
    const auto insert = [&](size_t at) {
        if (at + MinMatch > size) return;
        const uint32_t h = hash(at);
        prev[at & (Window - 1)] = head[h];
        head[h] = static_cast<int32_t>(at);
    };
    size_t at = 0;
    while (at < size) {
        size_t best = 0, best_distance = 0;
        if (at + MinMatch <= size) {
            const size_t limit = std::min(MaxMatch, size - at);
            int32_t candidate = head[hash(at)];
            for (unsigned chain = 0; candidate >= 0 && chain < MaxChain; ++chain) {
                const size_t c = static_cast<size_t>(candidate);
                if (at - c > Window) break; // chains only get older
                if (p[c + best] == p[at + best]) {
                    size_t length = 0;
                    while (length < limit && p[c + length] == p[at + length]) ++length;
                    if (length > best) {
                        best = length;
                        best_distance = at - c;
                        if (length == limit) break;
                    }
                }
                candidate = prev[c & (Window - 1)];
            }
        }
        if (best >= MinMatch) {
            deflate_match(bits, static_cast<unsigned>(best), static_cast<unsigned>(best_distance));
            for (size_t k = 0; k < best; ++k) insert(at + k);
            at += best;
        } else {
            deflate_symbol(bits, p[at]);
            insert(at);
            ++at;
        }
    }
    deflate_symbol(bits, 256); // end of block
    bits.finish();
    return std::move(bits.out);
}

SaveResult make_save_zip(const std::wstring& game, const SaveSlot& slot, DWORD cap, std::string& zip) {
    const SaveResult unavailable{"save_unavailable", "The selected save changed or could not be read."};
    const SaveResult too_large{"save_too_large", "The save is too large even when packed."};
    constexpr size_t ExpandedLimit = 64u * 1024 * 1024; // the bot's MAX_EXPANDED
    static constexpr size_t Members = std::size(SaveMembers);
    const auto root = game + L"\\saves";
    const auto folder = root + L"\\" + slot.folder;
    std::array<std::string, Members> packed{};
    std::array<uint32_t, Members> crcs{}, sizes{};
    std::array<bool, Members> deflated{};
    {
        SaveHandle root_handle, folder_handle;
        if (!open_save_directory(root, root_handle) || !open_save_directory(folder, folder_handle))
            return unavailable;
        std::array<SaveHandle, Members> handles{};
        size_t expanded = 0;
        for (size_t i = 0; i < slot.files.size(); ++i) {
            SaveFile current;
            if (!open_save_member(folder, SaveMembers[i], true, handles[i], current) ||
                !same_save_file(slot.files[i], current)) return unavailable;
            if (!current.present) continue;
            if (current.info.nFileSizeHigh || current.info.nFileSizeLow > ExpandedLimit - expanded) return too_large;
            expanded += current.info.nFileSizeLow;
        }
        std::string raw;
        for (size_t i = 0; i < slot.files.size(); ++i) {
            if (!slot.files[i].present) continue;
            const DWORD size = slot.files[i].info.nFileSizeLow;
            raw.resize(size);
            DWORD read = 0;
            if (size && (!ReadFile(handles[i].value, raw.data(), size, &read, nullptr) || read != size))
                return unavailable;
            if (!required_save_signature(i, raw.data()))
                return {"invalid_save_files", "The required save files could not be opened."};
            crcs[i] = zip_crc(raw.data(), size);
            sizes[i] = size;
            packed[i] = zip_deflate(reinterpret_cast<const unsigned char*>(raw.data()), size);
            deflated[i] = packed[i].size() < raw.size();
            if (!deflated[i]) packed[i] = raw;
        }
    } // read handles close here, before any HTTP

    const auto build = [&](bool required_only) {
        zip.clear();
        std::string central;
        unsigned count = 0;
        for (size_t i = 0; i < Members; ++i) {
            if (!slot.files[i].present || (required_only && !SaveMembers[i].required)) continue;
            const std::string_view name(SaveMembers[i].zip_name);
            const auto offset = static_cast<uint32_t>(zip.size());
            const unsigned version = deflated[i] ? 20 : 10;
            zip_number(zip, 0x04034b50, 4);
            zip_number(zip, version); // ZIP 2.0 for Deflate, 1.0 for Stored
            zip_number(zip, 0); // flags
            zip_number(zip, deflated[i] ? 8 : 0); // method
            zip_number(zip, 0); // DOS time
            zip_number(zip, 0x21); // DOS date 1980-01-01
            zip_number(zip, crcs[i], 4);
            zip_number(zip, static_cast<uint32_t>(packed[i].size()), 4);
            zip_number(zip, sizes[i], 4);
            zip_number(zip, static_cast<uint32_t>(name.size()));
            zip_number(zip, 0); // extra field size
            zip.append(name.data(), name.size());
            zip += packed[i];

            zip_number(central, 0x02014b50, 4);
            zip_number(central, 20); // made by DOS, ZIP 2.0
            zip_number(central, version);
            central.append(zip, offset + 6, 24); // flags through extra field size
            zip_number(central, 0); // comment size
            zip_number(central, 0); // disk number
            zip_number(central, 0); // internal attributes
            zip_number(central, 0, 4); // external attributes
            zip_number(central, offset, 4);
            central.append(name.data(), name.size());
            ++count;
        }
        const auto central_offset = static_cast<uint32_t>(zip.size());
        zip += central;
        zip_number(zip, 0x06054b50, 4);
        zip_number(zip, 0, 4); // disks
        zip_number(zip, count);
        zip_number(zip, count);
        zip_number(zip, static_cast<uint32_t>(central.size()), 4);
        zip_number(zip, central_offset, 4);
        zip_number(zip, 0); // archive comment size
        return zip.size() <= cap;
    };
    if (build(false) || build(true)) return {};
    zip.clear();
    return too_large;
}

SaveResult upload_save(const ReportOrigin& origin, const Reply& reply,
                       const std::wstring& game, const SaveSlot& slot) {
    constexpr SaveResult unresolved{"save_unconfirmed", "The save could not be confirmed."};
    if (!reply.save.present) return {"no_offer", "Private save upload is unavailable."};
    if (reply.save.token.empty() || !reply.save.cap)
        return {"invalid_offer", "Private save upload is unavailable."};
    try {
        std::string zip;
        const auto packed = make_save_zip(game, slot, reply.save.cap, zip);
        if (packed.reason) return packed;
        auto headers = L"Content-Type: application/zip\r\nX-KJA-Issue: " +
            std::to_wstring(reply.issue) + L"\r\nX-KJA-Save-Token: " + reply.save.token + L"\r\n";
        const auto response = post_http(origin, L"/report/save", std::move(headers), std::move(zip), SaveDeadlineMs, true);
        static const std::regex receipt(R"rx(^\s*\{\s*"ok"\s*:\s*true\s*,\s*"ref"\s*:\s*"S-[A-Z2-7]{10}"\s*\}\s*$)rx");
        if (response.status == 201 && std::regex_match(response.body, receipt))
            return {"attached", "Save attached privately.", response.status};
        static const std::regex refusal(R"rx(^\s*\{\s*"ok"\s*:\s*false\s*,\s*"reason"\s*:\s*"([a-z_]+)"\s*,)rx");
        std::smatch match;
        if (std::regex_search(response.body, match, refusal)) {
            // Show only locally known messages and log only allowlisted reasons.
            static constexpr SaveResult errors[] = {
                {"method_not_allowed", "Private save upload is unavailable.", 405},
                {"invalid_save_token", "This private save link is no longer valid.", 401},
                {"save_in_progress", "A save is already being sent for this report.", 409},
                {"length_required", "The save size is missing.", 411},
                {"save_too_large", "The save is too large.", 413},
                {"empty_save", "The save is empty.", 400},
                {"unsupported_save_format", "Send the save as a zip file.", 415},
                {"unsupported_expectation", "The save could not be sent.", 417},
                {"save_read_timeout", "Sending the save took too long.", 408},
                {"incomplete_save", "The save did not arrive in full.", 400},
                {"invalid_zip", "The save file could not be opened.", 400},
                {"unsafe_save_path", "The save contains a file in an unexpected place.", 400},
                {"too_many_files", "The save contains too many files.", 400},
                {"save_expands_too_large", "The save is too large when opened.", 413},
                {"unsupported_save_file", "The save contains a file that is not allowed.", 400},
                {"missing_save_files", "The save is missing required files.", 400},
                {"invalid_save_files", "The required save files could not be opened.", 400},
                {"save_exists", "A save is already attached to this report.", 409},
                {"save_store_failed", "We could not confirm that your save was stored.", 502},
                {"save_notice_failed", "Your save was stored, but we could not confirm the note on your report.", 502},
            };
            for (const auto& error : errors)
                if (error.status == response.status && match[1] == error.reason) return error;
        }
        return {unresolved.reason, unresolved.note, response.status};
    } catch (...) {
        return unresolved;
    }
}

bool save_enabled(const std::wstring& ini) {
    return GetPrivateProfileIntW(L"kja", L"bugreport_save", 1, ini.c_str()) == 1;
}

void omit_save_log(std::string& lines) {
    for (size_t start = 0; start < lines.size();) {
        const auto end = lines.find('\n', start);
        const size_t length = end == lines.npos ? lines.size() - start : end - start + 1;
        if (std::string_view(lines.data() + start, length).find("REPORT63 v001 save=") != std::string_view::npos)
            lines.erase(start, length);
        else start += length;
    }
}

enum class Operation { Preview, Saved, Send };
struct Job {
    Operation op = Operation::Preview;
    std::wstring ini, queue, game, log_file, id;
    std::string description, module, area, position = "null", campaign, client, body, note;
    unsigned issue = 0;
    bool persisted = false;
    bool save_controls = false, want_save = false;
    std::vector<SaveSlot> saves;
    SaveSlot selected_save;
    SaveResult save_result;
    volatile LONG accepted_issue = 0;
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
    return local_bytes(ini_value(job.ini, L"bugreport_version", L"unknown").c_str(), CP_UTF8);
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
    omit_save_log(log_lines);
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
            if (job.op == Operation::Preview) {
                build_preview(job, key);
                if (!job.body.empty() && save_enabled(job.ini)) {
                    job.save_controls = true;
                    try { job.saves = newest_saves(job.game); }
                    catch (...) { job.saves.clear(); }
                }
            } else {
                const bool fresh = job.id.empty();
                if (fresh) job.id = new_id();
                const auto file = job.queue + L"\\" + job.id + L".json";
                if (job.id.empty() || !real_queue(job.queue, fresh) || job.body.empty() ||
                    job.body.size() > BodyLimit || (fresh && !persist(file, job.body))) {
                    job.note = "Could not save the report to patches/bug_reports. Nothing was sent.";
                    return 0;
                }
                job.persisted = true;
                const bool want_save = job.want_save && save_enabled(job.ini);
                const auto origin = report_origin(ini_value(job.ini, L"bugreport_url"));
                const auto reply = send_http(origin, key, job.id, job.body, want_save);
                job.issue = reply.issue;
                if (job.issue) {
                    const bool removed = DeleteFileW(file.c_str()) != FALSE;
                    if (want_save) {
                        if (reply.save.cap) InterlockedExchange(&job.accepted_issue, static_cast<LONG>(job.issue));
                        job.save_result = upload_save(origin, reply, job.game, job.selected_save);
                    } else if (job.want_save) {
                        job.save_result = {"save_disabled", "Private save upload is disabled."};
                    }
                    if (!removed) job.note = "The delivered local copy could not be removed.";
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

enum class Action { None, Open, Preview, Saved, Send, Edit, Cancel, ToggleSave, Save1, Save2, Save3 };
struct Hit { kja_console02::Rect rect{}; Action action = Action::None; };
std::array<Hit, 7> hits{};
unsigned hit_count = 0;
float width = 0, height = 0, mouse_x = -1, mouse_y = -1;
bool panel = false, discard = false;
Action requested = Action::None;
std::string draft, body, status;
std::wstring saved_id;
bool review_save_controls = false, include_save = false;
std::vector<SaveSlot> review_saves;
size_t save_index = 0;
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
    review_save_controls = include_save = false;
    review_saves.clear();
    save_index = 0;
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
        else if (!thread && review && ctrl && w == 'I') requested = Action::ToggleSave;
        else if (!thread && review && ctrl && w >= '1' && w <= '3')
            requested = static_cast<Action>(static_cast<unsigned>(Action::Save1) + w - '1');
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
        job->client = control.requested ? "KJA (JKA mode)" : "KJA (Classic mode)"; // Player mode, not console-held ownership
        job->client += " | bridge build ";
        job->client += BridgeBuild;
        job->description = draft;
    } else if (op == Operation::Send) {
        job->id = saved_id;
        job->body = body;
        job->want_save = include_save && save_index < review_saves.size();
        if (job->want_save) job->selected_save = review_saves[save_index];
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
            if (finished->save_result.reason)
                log("REPORT63 v001 save=%s http=%lu", finished->save_result.reason, finished->save_result.status);
            if (!discard) {
                if (finished->save_result.reason) result += " " + std::string(finished->save_result.note);
                status = result;
                if (finished->issue) {
                    body.clear();
                    saved_id.clear();
                    review_save_controls = include_save = false;
                    review_saves.clear();
                    save_index = 0;
                    draft.clear();
                    caret = scroll = preview_columns = 0;
                    preview_lines.clear();
                } else if (finished->persisted) saved_id = std::move(finished->id);
            }
        } else if (!discard) {
            body = std::move(finished->body);
            saved_id = std::move(finished->id);
            review_save_controls = finished->save_controls;
            review_saves = std::move(finished->saves);
            include_save = !review_saves.empty();
            save_index = 0;
            status = std::move(finished->note);
            scroll = preview_columns = 0;
        }
    } else if (thread && !discard && running->op == Operation::Send) {
        const auto accepted = InterlockedCompareExchange(&running->accepted_issue, 0, 0);
        if (accepted && status == "Sending report...")
            status = "Report sent: issue #" + std::to_string(accepted) + ". Sending save privately...";
    }
    const Action action = requested;
    requested = Action::None;
    if (action == Action::Open) open_panel();
    else if (action == Action::Cancel) close_panel();
    else if (panel && !thread) {
        if (action == Action::Saved) start(Operation::Saved);
        else if (action == Action::Preview && body.empty()) start(Operation::Preview);
        else if (action == Action::Send && !body.empty()) start(Operation::Send);
        else if (action == Action::ToggleSave && !body.empty() && !review_saves.empty())
            include_save = !include_save;
        else if (action >= Action::Save1 && action <= Action::Save3 && !body.empty()) {
            const auto index = static_cast<unsigned>(action) - static_cast<unsigned>(Action::Save1);
            if (index < review_saves.size()) save_index = index;
        } else if (action == Action::Edit) {
            body.clear();
            saved_id.clear();
            review_save_controls = include_save = false;
            review_saves.clear();
            save_index = 0;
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
    const bool save_controls = review && review_save_controls;
    const float text_top = top - 49, text_bottom = bottom + (save_controls ? 106 : 57);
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
        " of " + std::to_string(lines.size()) + " | Public on GitHub after Send" :
        std::to_string(draft.size()) + " / 4000 characters") : status;
    console02_text(109, footer, left + 10, bottom + 43, 12, panel_w - 20);
    const auto if_ready = [](Action action) { return thread ? Action::None : action; };
    if (save_controls) {
        const bool can_pick = !review_saves.empty();
        button(113, include_save ? "[x] Include my save (sent privately to the developers)" :
            "[ ] Include my save (sent privately to the developers)",
            {left + 9, bottom + 78, panel_w - 18, 22}, can_pick ? if_ready(Action::ToggleSave) : Action::None);
        if (!can_pick) {
            console02_text(114, "No readable saves for this campaign.", left + 15, bottom + 65, 12, panel_w - 30);
        } else {
            const float slot_width = (panel_w - 30) / 3;
            for (size_t i = 0; i < review_saves.size(); ++i) {
                const auto label = std::string(i == save_index ? "(*) " : "( ) ") +
                    std::to_string(i + 1) + ": " + local_bytes(review_saves[i].folder.c_str(), CP_ACP);
                button(unsigned(114 + i), label.c_str(),
                       {left + 9 + i * (slot_width + 6), bottom + 54, slot_width, 22},
                       if_ready(static_cast<Action>(static_cast<unsigned>(Action::Save1) + i)));
            }
        }
    }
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
