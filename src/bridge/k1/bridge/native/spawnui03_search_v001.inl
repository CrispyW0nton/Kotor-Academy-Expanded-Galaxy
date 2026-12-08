// Included after SpawnuiRow and the shared console vectors are declared.
#include "spawnui03_index_v001.h"

static std::vector<int> spawnui03_index_rows;

static void spawnui03_bind_index() {
    std::map<std::string, int> by_utc;
    for (size_t i = 0; i < spawnui_rows.size(); ++i) by_utc.emplace(spawnui_rows[i].meta->utc, int(i));
    for (const char* utc : kja_spawnui03_index::ids) {
        const auto it = by_utc.find(utc);
        spawnui03_index_rows.push_back(it == by_utc.end() ? -1 : it->second);
    }
}

static void spawnui03_search(const std::string& query) {
    using namespace kja_spawnui03_index;
    std::vector<const Term*> required;
    std::string key;
    const auto add_key = [&]() {
        if (key.empty()) return true;
        const auto end = std::end(terms);
        const auto found = std::lower_bound(
            std::begin(terms), end, key, [](const Term& term, const std::string& input) { return term.word < input; });
        if (found == end || key != found->word) return false;
        if (std::find(required.begin(), required.end(), found) == required.end()) required.push_back(found);
        key.clear();
        return true;
    };
    for (char c : query) {
        if (c >= 'A' && c <= 'Z') c += ('a' - 'A');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')
            key += c;
        else if (!add_key())
            return;
    }
    if (!add_key()) return;
    if (required.empty()) {
        for (size_t i = 0; i < spawnui_rows.size(); ++i) spawnui_filtered.push_back(int(i));
        return;
    }
    std::sort(required.begin(), required.end(),
              [](const Term* a, const Term* b) { return a->end - a->begin < b->end - b->begin; });
    std::vector<std::pair<int, int>> ranked;
    for (auto i = required[0]->begin; i < required[0]->end; ++i) {
        const auto entry = postings[i];
        const int row = spawnui03_index_rows[entry.row];
        // Underscore pieces of supplemental provenance alone do not identify an actor.
        if (row < 0 || entry.score < 16) continue;
        int score = entry.score;
        for (size_t t = 1; t < required.size(); ++t) {
            const auto finish = postings + required[t]->end;
            const auto hit = std::lower_bound(postings + required[t]->begin, finish, entry.row,
                                              [](const Posting& p, unsigned short id) { return p.row < id; });
            if (hit == finish || hit->row != entry.row || hit->score < 16) {
                score = 0;
                break;
            }
            score += hit->score;
        }
        if (score) ranked.emplace_back(-score, row);
    }
    std::sort(ranked.begin(), ranked.end());
    for (const auto& hit : ranked) spawnui_filtered.push_back(hit.second);
}
