#define WIN32_LEAN_AND_MEAN
#include "settings_search.h"
#include <wctype.h>

static BOOL contains_text_ci(const WCHAR *text, const WCHAR *word, size_t length) {
    for (const WCHAR *start = text; *start; start++) {
        size_t i = 0;
        while (i < length && start[i] && towlower(start[i]) == towlower(word[i])) i++;
        if (i == length) return TRUE;
    }
    return FALSE;
}

static BOOL matches_search(const SearchTarget *target, const WCHAR *query) {
    BOOL matched_word = FALSE;
    while (*query) {
        while (iswspace(*query)) query++;
        if (!*query) break;
        const WCHAR *word = query;
        while (*query && !iswspace(*query)) query++;
        size_t length = (size_t)(query - word);
        if (!contains_text_ci(target->label, word, length) &&
            !contains_text_ci(target->key, word, length) &&
            !contains_text_ci(target->page_label, word, length) &&
            !contains_text_ci(target->category_label, word, length)) return FALSE;
        matched_word = TRUE;
    }
    return matched_word;
}

int settings_search(const SearchTarget targets[], int count, const WCHAR *query, int matches[]) {
    int match_count = 0;
    for (int i = 0; i < count; i++) {
        const SearchTarget *target = &targets[i];
        if (!matches_search(target, query)) continue;

        int insert = match_count;
        while (insert > 0 && lstrcmpiW(targets[matches[insert - 1]].label, target->label) > 0) {
            matches[insert] = matches[insert - 1];
            insert--;
        }
        matches[insert] = i;
        match_count++;
    }
    return match_count;
}
