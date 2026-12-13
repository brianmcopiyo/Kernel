#include "internal.h"

int str_equals(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int str_starts_with(const char *str, const char *prefix) {
    while (*prefix != '\0') {
        if (*str != *prefix) {
            return 0;
        }
        str++;
        prefix++;
    }
    return 1;
}

char to_lower_ascii(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

int str_contains(const char *haystack, const char *needle) {
    if (*needle == '\0') {
        return 1;
    }
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (needle[j] != '\0' && haystack[i + j] == needle[j]) {
            j++;
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

int str_contains_icase(const char *haystack, const char *needle) {
    if (*needle == '\0') {
        return 1;
    }
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (needle[j] != '\0' &&
               to_lower_ascii(haystack[i + j]) == to_lower_ascii(needle[j])) {
            j++;
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

int str_greater_ascii(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return (uint8_t)a[i] > (uint8_t)b[i];
        }
        i++;
    }
    return a[i] != '\0' && b[i] == '\0';
}

size_t str_len(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

void copy_str(char *dst, const char *src, size_t cap) {
    if (cap == 0) {
        return;
    }
    size_t i = 0;
    while (i + 1U < cap && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

int parse_size_dec(const char *s, size_t *out_val) {
    if (s == 0 || *s == '\0' || out_val == 0) {
        return -1;
    }
    size_t val = 0;
    while (*s != '\0') {
        if (*s < '0' || *s > '9') {
            return -1;
        }
        val = (val * 10U) + (size_t)(*s - '0');
        s++;
    }
    *out_val = val;
    return 0;
}

int wildcard_match(const char *pattern, const char *str) {
    const char *p = pattern;
    const char *s = str;
    const char *star_p = 0;
    const char *star_s = 0;

    while (*s != '\0') {
        if (*p == '?') {
            p++;
            s++;
        } else if (*p == '*') {
            star_p = p++;
            star_s = s;
        } else if (*p == *s) {
            p++;
            s++;
        } else if (star_p != 0) {
            p = star_p + 1;
            s = ++star_s;
        } else {
            return 0;
        }
    }

    while (*p == '*') {
        p++;
    }
    return *p == '\0';
}

int has_wildcard(const char *s) {
    while (*s != '\0') {
        if (*s == '*' || *s == '?') {
            return 1;
        }
        s++;
    }
    return 0;
}

int char_is_syntax(const char *s, size_t index) {
    int quote = 0;
    size_t i = 0;
    while (s[i] != '\0' && i <= index) {
        char c = s[i];
        if (c == '\\' && quote != '\'') {
            if (i + 1U == index) {
                return 0;
            }
            i += (s[i + 1U] != '\0') ? 2U : 1U;
            continue;
        }
        if (i == index) {
            return quote == 0;
        }
        if (quote == 0 && (c == '\'' || c == '"')) {
            quote = c;
        } else if (quote != 0 && c == (char)quote) {
            quote = 0;
        }
        i++;
    }
    return quote == 0;
}

void unquote_text(const char *src, char *dst, size_t cap) {
    if (cap == 0) {
        return;
    }
    size_t len = 0;
    int quote = 0;
    size_t i = 0;
    while (src[i] != '\0') {
        if (quote == 0 && (src[i] == '\'' || src[i] == '"')) {
            quote = src[i++];
            continue;
        }
        if (quote != 0 && src[i] == (char)quote) {
            quote = 0;
            i++;
            continue;
        }
        if (src[i] == '\\' && quote != '\'' && src[i + 1U] != '\0') {
            i++;
        }
        if (len + 1U < cap) {
            dst[len++] = src[i];
        }
        i++;
    }
    dst[len] = '\0';
}

int token_has_quoting(const char *tok) {
    for (size_t i = 0; tok[i] != '\0'; i++) {
        if (tok[i] == '\'' || tok[i] == '"' || tok[i] == '\\') {
            return 1;
        }
    }
    return 0;
}
