// Mintleaf Audio - lyric parsing: romaji / hiragana / katakana -> syllables
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <memory>

namespace mint::voice
{
enum Cons : int { C_None = 0, C_K, C_G, C_S, C_SH, C_Z, C_J, C_T, C_CH, C_TS, C_D, C_N, C_H, C_F, C_B, C_P, C_M, C_Y, C_R, C_L, C_W,
                  C_TH, C_DH, C_V, C_ZH, C_NG, C_RR, C_Count };   // RR = English approximant r
enum Vowel : int { V_A = 0, V_I, V_U, V_E, V_O, V_N, V_EO, V_EU, V_AE, V_IH, V_UH, V_ER, V_Count };
// EO = Korean ㅓ / English schwa-ʌ, EU = Korean ㅡ, AE = English æ, IH = ɪ, UH = ʊ, ER = ɝ
enum Lang : int { L_Auto = 0, L_Japanese, L_Korean, L_English };

struct Syllable
{
    int cons = C_None;
    int vowel = V_A;
    bool palatal = false;   // kya, nya, ...
    bool wglide = false;    // gwa, mwo, ... (rounded on-glide)
    std::vector<int> pre;   // consonants before 'cons' (onset clusters: s-t-r)
    int vowel2 = -1;        // diphthong off-glide target (sung towards the end of the note)
    std::vector<int> codas; // final consonants (sung on release / before the next syllable)
    bool codaReleased = false; // English stops are released, Korean finals are not
    std::string kana;       // hiragana (UTF-8), used for UTAU alias lookup
    std::string romaji;     // display text
};

namespace detail
{
    struct KanaEntry { const char* romaji; const char* kana; };

    inline const std::vector<KanaEntry>& table()
    {
        static const std::vector<KanaEntry> t = {
            // combos first (longest match)
            { "kya", "きゃ" }, { "kyu", "きゅ" }, { "kyo", "きょ" }, { "gya", "ぎゃ" }, { "gyu", "ぎゅ" }, { "gyo", "ぎょ" },
            { "sha", "しゃ" }, { "shu", "しゅ" }, { "she", "しぇ" }, { "sho", "しょ" }, { "shi", "し" },
            { "cha", "ちゃ" }, { "chu", "ちゅ" }, { "che", "ちぇ" }, { "cho", "ちょ" }, { "chi", "ち" }, { "tsu", "つ" },
            { "nya", "にゃ" }, { "nyu", "にゅ" }, { "nyo", "にょ" }, { "hya", "ひゃ" }, { "hyu", "ひゅ" }, { "hyo", "ひょ" },
            { "mya", "みゃ" }, { "myu", "みゅ" }, { "myo", "みょ" }, { "rya", "りゃ" }, { "ryu", "りゅ" }, { "ryo", "りょ" },
            { "bya", "びゃ" }, { "byu", "びゅ" }, { "byo", "びょ" }, { "pya", "ぴゃ" }, { "pyu", "ぴゅ" }, { "pyo", "ぴょ" },
            { "ja", "じゃ" }, { "ju", "じゅ" }, { "je", "じぇ" }, { "jo", "じょ" }, { "ji", "じ" },
            { "ka", "か" }, { "ki", "き" }, { "ku", "く" }, { "ke", "け" }, { "ko", "こ" },
            { "ga", "が" }, { "gi", "ぎ" }, { "gu", "ぐ" }, { "ge", "げ" }, { "go", "ご" },
            { "sa", "さ" }, { "si", "し" }, { "su", "す" }, { "se", "せ" }, { "so", "そ" },
            { "za", "ざ" }, { "zi", "じ" }, { "zu", "ず" }, { "ze", "ぜ" }, { "zo", "ぞ" },
            { "ta", "た" }, { "ti", "ち" }, { "tu", "つ" }, { "te", "て" }, { "to", "と" },
            { "da", "だ" }, { "di", "ぢ" }, { "du", "づ" }, { "de", "で" }, { "do", "ど" },
            { "na", "な" }, { "ni", "に" }, { "nu", "ぬ" }, { "ne", "ね" }, { "no", "の" },
            { "ha", "は" }, { "hi", "ひ" }, { "fu", "ふ" }, { "hu", "ふ" }, { "he", "へ" }, { "ho", "ほ" },
            { "ba", "ば" }, { "bi", "び" }, { "bu", "ぶ" }, { "be", "べ" }, { "bo", "ぼ" },
            { "pa", "ぱ" }, { "pi", "ぴ" }, { "pu", "ぷ" }, { "pe", "ぺ" }, { "po", "ぽ" },
            { "ma", "ま" }, { "mi", "み" }, { "mu", "む" }, { "me", "め" }, { "mo", "も" },
            { "ya", "や" }, { "yu", "ゆ" }, { "yo", "よ" },
            { "ra", "ら" }, { "ri", "り" }, { "ru", "る" }, { "re", "れ" }, { "ro", "ろ" },
            { "la", "ら" }, { "li", "り" }, { "lu", "る" }, { "le", "れ" }, { "lo", "ろ" },
            { "wa", "わ" }, { "wi", "うぃ" }, { "we", "うぇ" }, { "wo", "を" }, { "nn", "ん" },
            { "a", "あ" }, { "i", "い" }, { "u", "う" }, { "e", "え" }, { "o", "お" }, { "n", "ん" },
        };
        return t;
    }

    inline std::u32string decodeUtf8 (const std::string& s)
    {
        std::u32string out;
        size_t i = 0;
        while (i < s.size())
        {
            const unsigned char c = (unsigned char) s[i];
            char32_t cp = 0; int n = 0;
            if (c < 0x80) { cp = c; n = 1; }
            else if ((c >> 5) == 6) { cp = c & 0x1f; n = 2; }
            else if ((c >> 4) == 14) { cp = c & 0x0f; n = 3; }
            else if ((c >> 3) == 30) { cp = c & 0x07; n = 4; }
            else { ++i; continue; }
            if (i + (size_t) n > s.size()) break;
            for (int k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char) s[i + (size_t) k] & 0x3f);
            out.push_back (cp);
            i += (size_t) n;
        }
        return out;
    }

    inline std::string encodeUtf8 (const std::u32string& s)
    {
        std::string out;
        for (char32_t cp : s)
        {
            if (cp < 0x80) out.push_back ((char) cp);
            else if (cp < 0x800) { out.push_back ((char) (0xC0 | (cp >> 6))); out.push_back ((char) (0x80 | (cp & 0x3f))); }
            else if (cp < 0x10000) { out.push_back ((char) (0xE0 | (cp >> 12))); out.push_back ((char) (0x80 | ((cp >> 6) & 0x3f))); out.push_back ((char) (0x80 | (cp & 0x3f))); }
            else { out.push_back ((char) (0xF0 | (cp >> 18))); out.push_back ((char) (0x80 | ((cp >> 12) & 0x3f))); out.push_back ((char) (0x80 | ((cp >> 6) & 0x3f))); out.push_back ((char) (0x80 | (cp & 0x3f))); }
        }
        return out;
    }

    inline Syllable fromRomaji (const std::string& r, const std::string& kana)
    {
        Syllable s; s.romaji = r; s.kana = kana;
        const char last = r.empty() ? 'a' : r.back();
        if (r == "n" || r == "nn") { s.vowel = V_N; s.cons = C_None; return s; }
        switch (last) { case 'a': s.vowel = V_A; break; case 'i': s.vowel = V_I; break; case 'u': s.vowel = V_U; break;
                        case 'e': s.vowel = V_E; break; case 'o': s.vowel = V_O; break; default: s.vowel = V_A; }
        std::string c = r.substr (0, r.size() - 1);
        if (c.size() >= 2 && c.back() == 'y' && c != "y") { s.palatal = true; c.pop_back(); }
        if (c.empty()) s.cons = C_None;
        else if (c == "k") s.cons = C_K; else if (c == "g") s.cons = C_G; else if (c == "s") s.cons = C_S;
        else if (c == "sh") s.cons = C_SH; else if (c == "z") s.cons = C_Z; else if (c == "j") s.cons = C_J;
        else if (c == "t") s.cons = C_T; else if (c == "ch") s.cons = C_CH; else if (c == "ts") s.cons = C_TS;
        else if (c == "d") s.cons = C_D; else if (c == "n") s.cons = C_N; else if (c == "h") s.cons = C_H;
        else if (c == "f") s.cons = C_F; else if (c == "b") s.cons = C_B; else if (c == "p") s.cons = C_P;
        else if (c == "m") s.cons = C_M; else if (c == "y") s.cons = C_Y; else if (c == "r") s.cons = C_R;
        else if (c == "l") s.cons = C_L; else if (c == "w") s.cons = C_W;
        if (s.cons == C_SH || s.cons == C_CH || s.cons == C_J) s.palatal = true;
        return s;
    }

    inline std::string approxKana (int cons, int vowel)
    {
        static const char* vowelRom[V_Count] = { "a", "i", "u", "e", "o", "n", "o", "u", "a", "i", "u", "a" };
        static const char* consRom[C_Count] = { "", "k", "g", "s", "sh", "z", "j", "t", "ch", "ts", "d", "n", "h", "f", "b", "p", "m", "y", "r", "r", "w",
                                                "s", "z", "b", "j", "n", "r" };
        if (vowel == V_N) return "ん";
        const std::string r = std::string (consRom[cons < 0 || cons >= C_Count ? 0 : cons]) + vowelRom[vowel < 0 || vowel >= V_Count ? 0 : vowel];
        for (const auto& e : table()) if (r == e.romaji) return e.kana;
        for (const auto& e : table()) if (std::string (vowelRom[vowel]) == e.romaji) return e.kana;
        return "あ";
    }

    //==========================================================================
    // Korean (Hangul): initial (19) + medial (21) + final (28)
    inline Syllable hangulSyllable (char32_t c, int& linkCons)
    {
        const int idx = (int) (c - 0xAC00);
        const int L = idx / 588, V = (idx % 588) / 28, T = idx % 28;
        static const int   initCons[19] = { C_G, C_K, C_N, C_D, C_T, C_R, C_M, C_B, C_P, C_S, C_S, C_None, C_J, C_CH, C_CH, C_K, C_T, C_P, C_H };
        static const char* initRom[19]  = { "g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h" };
        struct Med { int v; int glide; const char* rom; };
        static const Med med[21] = { { V_A, 0, "a" }, { V_E, 0, "ae" }, { V_A, 1, "ya" }, { V_E, 1, "yae" }, { V_EO, 0, "eo" }, { V_E, 0, "e" },
                                     { V_EO, 1, "yeo" }, { V_E, 1, "ye" }, { V_O, 0, "o" }, { V_A, 2, "wa" }, { V_E, 2, "wae" }, { V_E, 2, "oe" },
                                     { V_O, 1, "yo" }, { V_U, 0, "u" }, { V_EO, 2, "wo" }, { V_E, 2, "we" }, { V_I, 2, "wi" }, { V_U, 1, "yu" },
                                     { V_EU, 0, "eu" }, { V_I, 0, "ui" }, { V_I, 0, "i" } };
        // final consonant as sung (unreleased) and the consonant it becomes before a vowel (liaison)
        static const int   finCons[28] = { -1, C_K, C_K, C_K, C_N, C_N, C_N, C_T, C_L, C_K, C_M, C_L, C_L, C_L, C_P, C_L,
                                           C_M, C_P, C_P, C_T, C_T, C_NG, C_T, C_T, C_K, C_T, C_P, C_T };
        static const int   finLink[28] = { -1, C_G, C_K, C_S, C_N, C_J, C_N, C_D, C_R, C_G, C_M, C_B, C_S, C_T, C_P, C_R,
                                           C_M, C_B, C_S, C_S, C_S, -1, C_J, C_CH, C_K, C_T, C_P, -2 };
        static const char* finRom[28]  = { "", "k", "k", "k", "n", "n", "n", "t", "l", "l", "l", "l", "l", "l", "l", "l",
                                           "m", "p", "p", "t", "t", "ng", "t", "t", "k", "t", "p", "t" };
        Syllable s;
        s.cons = initCons[L]; s.vowel = med[V].v;
        if (finCons[T] >= 0) s.codas.push_back (finCons[T]);
        linkCons = finLink[T];
        if (med[V].glide == 1) { if (s.cons == C_None) s.cons = C_Y; else s.palatal = true; }
        if (med[V].glide == 2) { if (s.cons == C_None) s.cons = C_W; else s.wglide = true; }
        if (s.cons == C_SH || s.cons == C_CH || s.cons == C_J) s.palatal = true;
        s.romaji = std::string (initRom[L]) + med[V].rom + finRom[T];
        s.kana = approxKana (s.cons, s.vowel);
        return s;
    }

    //==========================================================================
    // English: CMU pronouncing dictionary (set by the host plugin) + letter-to-sound fallback
    inline std::shared_ptr<const std::unordered_map<std::string, std::string>>& englishDictSlot()
    {
        static std::shared_ptr<const std::unordered_map<std::string, std::string>> d;
        return d;
    }

    struct Ph { int c = -1; int v = -1; int v2 = -1; };   // consonant or vowel (+ diphthong glide)

    inline Ph arpa (const std::string& p)
    {
        static const std::unordered_map<std::string, Ph> m = {
            { "B", { C_B } }, { "CH", { C_CH } }, { "D", { C_D } }, { "DH", { C_DH } }, { "F", { C_F } }, { "G", { C_G } }, { "HH", { C_H } },
            { "JH", { C_J } }, { "K", { C_K } }, { "L", { C_L } }, { "M", { C_M } }, { "N", { C_N } }, { "NG", { C_NG } }, { "P", { C_P } },
            { "R", { C_RR } }, { "S", { C_S } }, { "SH", { C_SH } }, { "T", { C_T } }, { "TH", { C_TH } }, { "V", { C_V } }, { "W", { C_W } },
            { "Y", { C_Y } }, { "Z", { C_Z } }, { "ZH", { C_ZH } },
            { "AA", { -1, V_A } }, { "AE", { -1, V_AE } }, { "AH", { -1, V_EO } }, { "AO", { -1, V_O } }, { "AW", { -1, V_A, V_UH } },
            { "AY", { -1, V_A, V_IH } }, { "EH", { -1, V_E } }, { "ER", { -1, V_ER } }, { "EY", { -1, V_E, V_IH } }, { "IH", { -1, V_IH } },
            { "IY", { -1, V_I } }, { "OW", { -1, V_O, V_UH } }, { "OY", { -1, V_O, V_IH } }, { "UH", { -1, V_UH } }, { "UW", { -1, V_U } } };
        auto it = m.find (p);
        return it == m.end() ? Ph {} : it->second;
    }

    // crude letter-to-sound rules for words that are not in the dictionary
    inline std::vector<std::string> letterToSound (const std::string& w)
    {
        std::vector<std::string> out;
        auto isV = [] (char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y'; };
        for (size_t i = 0; i < w.size();)
        {
            const std::string two = w.substr (i, 2);
            if (two == "th") { out.push_back ("TH"); i += 2; continue; }
            if (two == "sh") { out.push_back ("SH"); i += 2; continue; }
            if (two == "ch") { out.push_back ("CH"); i += 2; continue; }
            if (two == "ng") { out.push_back ("NG"); i += 2; continue; }
            if (two == "ph") { out.push_back ("F"); i += 2; continue; }
            if (two == "ck") { out.push_back ("K"); i += 2; continue; }
            if (two == "ee" || two == "ea") { out.push_back ("IY"); i += 2; continue; }
            if (two == "oo") { out.push_back ("UW"); i += 2; continue; }
            if (two == "ou" || two == "ow") { out.push_back ("AW"); i += 2; continue; }
            if (two == "ai" || two == "ay") { out.push_back ("EY"); i += 2; continue; }
            if (two == "oa") { out.push_back ("OW"); i += 2; continue; }
            const char c = w[i];
            const bool last = i + 1 == w.size();
            switch (c)
            {
                case 'a': out.push_back ("AE"); break;
                case 'e': if (! last) out.push_back ("EH"); break;
                case 'i': out.push_back ("IH"); break;
                case 'o': out.push_back ("AA"); break;
                case 'u': out.push_back ("AH"); break;
                case 'y': out.push_back (i == 0 ? "Y" : (last ? "IY" : "IH")); break;
                case 'b': out.push_back ("B"); break; case 'c': out.push_back ((i + 1 < w.size() && (w[i + 1] == 'e' || w[i + 1] == 'i')) ? "S" : "K"); break;
                case 'd': out.push_back ("D"); break; case 'f': out.push_back ("F"); break; case 'g': out.push_back ("G"); break;
                case 'h': out.push_back ("HH"); break; case 'j': out.push_back ("JH"); break; case 'k': out.push_back ("K"); break;
                case 'l': out.push_back ("L"); break; case 'm': out.push_back ("M"); break; case 'n': out.push_back ("N"); break;
                case 'p': out.push_back ("P"); break; case 'q': out.push_back ("K"); break; case 'r': out.push_back ("R"); break;
                case 's': out.push_back ("S"); break; case 't': out.push_back ("T"); break; case 'v': out.push_back ("V"); break;
                case 'w': out.push_back ("W"); break; case 'x': out.push_back ("K"); out.push_back ("S"); break; case 'z': out.push_back ("Z"); break;
                default: break;
            }
            ++i;
        }
        bool hasV = false; for (auto& p : out) if (arpa (p).v >= 0) hasV = true;
        if (! hasV && ! out.empty()) out.push_back ("AH");
        (void) isV;
        return out;
    }

    inline void englishWord (const std::string& word, std::vector<Syllable>& out)
    {
        std::vector<std::string> phones;
        const auto& dict = englishDictSlot();
        if (dict)
        {
            auto it = dict->find (word);
            if (it != dict->end()) { std::istringstream ss (it->second); std::string p; while (ss >> p) phones.push_back (p); }
        }
        if (phones.empty()) phones = letterToSound (word);
        std::vector<Ph> ph; for (auto& p : phones) { const auto x = arpa (p); if (x.c >= 0 || x.v >= 0) ph.push_back (x); }
        std::vector<size_t> nuclei; for (size_t i = 0; i < ph.size(); ++i) if (ph[i].v >= 0) nuclei.push_back (i);
        if (nuclei.empty()) return;
        static const std::unordered_set<std::string> onsets = {
            "P RR", "P L", "B RR", "B L", "T RR", "D RR", "K RR", "K L", "G RR", "G L", "F RR", "F L", "TH RR", "SH RR", "S P", "S T", "S K",
            "S M", "S N", "S L", "S W", "T W", "K W", "D W", "G W", "S P RR", "S P L", "S T RR", "S K RR", "S K W", "P Y", "B Y", "K Y", "F Y",
            "M Y", "H Y", "V Y", "S K Y", "TH W" };
        static const char* cname[C_Count] = { "", "K", "G", "S", "SH", "Z", "J", "T", "CH", "TS", "D", "N", "H", "F", "B", "P", "M", "Y", "R", "L", "W", "TH", "DH", "V", "ZH", "NG", "RR" };
        auto legal = [&] (size_t a, size_t b) {   // consonants [a, b) as an onset
            if (b - a <= 1) return true;
            std::string k; for (size_t i = a; i < b; ++i) { if (! k.empty()) k += ' '; k += cname[ph[i].c]; }
            return onsets.count (k) > 0;
        };
        // split points: onset of each syllable starts at 'start[n]'
        std::vector<size_t> start (nuclei.size());
        start[0] = 0;
        for (size_t n = 1; n < nuclei.size(); ++n)
        {
            size_t a = nuclei[n - 1] + 1, b = nuclei[n];
            size_t st = b;
            while (st > a && legal (st - 1, b)) --st;   // maximal legal onset
            start[n] = st;
        }
        static const char* vname[V_Count] = { "a", "ee", "oo", "e", "o", "n", "uh", "eu", "ae", "i", "u", "er" };
        static const char* cdisp[C_Count] = { "", "k", "g", "s", "sh", "z", "j", "t", "ch", "ts", "d", "n", "h", "f", "b", "p", "m", "y", "r", "l", "w", "th", "dh", "v", "zh", "ng", "r" };
        for (size_t n = 0; n < nuclei.size(); ++n)
        {
            Syllable s;
            const size_t a = start[n], v = nuclei[n];
            const size_t end = n + 1 < nuclei.size() ? start[n + 1] : ph.size();
            std::vector<int> onset; for (size_t i = a; i < v; ++i) onset.push_back (ph[i].c);
            if (! onset.empty()) { s.cons = onset.back(); onset.pop_back(); s.pre = onset; }
            s.vowel = ph[v].v; s.vowel2 = ph[v].v2;
            for (size_t i = v + 1; i < end; ++i) s.codas.push_back (ph[i].c);
            s.codaReleased = true;
            if (s.cons == C_SH || s.cons == C_CH || s.cons == C_J || s.cons == C_ZH) s.palatal = true;
            std::string d; for (int c : s.pre) d += cdisp[c]; d += cdisp[s.cons]; d += vname[s.vowel];
            if (s.vowel2 >= 0) d += s.vowel2 == V_IH ? "y" : "w";
            for (int c : s.codas) d += cdisp[c];
            s.romaji = d;
            s.kana = approxKana (s.cons, s.vowel);
            out.push_back (s);
        }
    }

    // a Latin token that reads completely as Japanese romaji
    inline bool isRomajiToken (const std::u32string& tok)
    {
        const auto& tab = table();
        size_t i = 0;
        while (i < tok.size())
        {
            bool ok = false;
            for (int len = 3; len >= 1 && ! ok; --len)
            {
                if (i + (size_t) len > tok.size()) continue;
                const auto piece = encodeUtf8 (tok.substr (i, (size_t) len));
                for (const auto& e : tab) if (piece == e.romaji) { ok = true; i += (size_t) len; break; }
            }
            if (! ok) return false;
        }
        return ! tok.empty();
    }

    inline void japanese (const std::u32string& text, std::vector<Syllable>& out)
    {
        const auto& tab = table();
        size_t i = 0;
        while (i < text.size())
        {
            const char32_t c = text[i];
            if (c == 0x30FC || c == '-' || c == 0x2015 || c == 0x2010 || c == 0xFF0D) // long vowel mark: repeat vowel
            {
                if (! out.empty())
                {
                    Syllable s; s.vowel = out.back().vowel; s.cons = C_None;
                    s.kana = approxKana (C_None, s.vowel); s.romaji = "-";
                    // a held vowel takes over the final consonants / off-glide: "님은-" = "으~ㄴ", not "으 느"
                    s.vowel2 = out.back().vowel2; out.back().vowel2 = -1;
                    s.codas = std::move (out.back().codas); out.back().codas.clear();
                    s.codaReleased = out.back().codaReleased;
                    out.push_back (s);
                }
                ++i; continue;
            }
            if (c == 0x3063 || c == 0x30C3) { ++i; continue; } // small tsu (ignored)
            bool matched = false;
            for (int len = 3; len >= 1 && ! matched; --len)
            {
                if (i + (size_t) len > text.size()) continue;
                const auto pieceUtf8 = encodeUtf8 (text.substr (i, (size_t) len));
                for (const auto& e : tab)
                {
                    if (pieceUtf8 == e.romaji || pieceUtf8 == e.kana)
                    {
                        if (pieceUtf8 == "n" && i + 1 < text.size())
                        {
                            const char32_t nx = text[i + 1];
                            if (nx == 'a' || nx == 'i' || nx == 'u' || nx == 'e' || nx == 'o' || nx == 'y') continue;
                        }
                        out.push_back (fromRomaji (e.romaji, e.kana));
                        i += (size_t) len;
                        matched = true;
                        break;
                    }
                }
            }
            if (! matched)
            {
                static const char32_t smallV[] = { 0x3041, 0x3043, 0x3045, 0x3047, 0x3049 };
                for (int v = 0; v < 5; ++v)
                    if (c == smallV[v] && ! out.empty()) { out.back().vowel = v; matched = true; }
                ++i;
            }
        }
    }
} // namespace detail

// Install the English pronouncing dictionary ("word PH1 PH2 ..." per line, lower-case words).
inline void setEnglishDictionary (const std::string& text)
{
    auto m = std::make_shared<std::unordered_map<std::string, std::string>>();
    m->reserve (140000);
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line))
    {
        const auto sp = line.find (' ');
        if (sp == std::string::npos) continue;
        (*m)[line.substr (0, sp)] = line.substr (sp + 1);
    }
    detail::englishDictSlot() = m;
}
inline bool hasEnglishDictionary() { return detail::englishDictSlot() != nullptr; }

// Parse lyrics. Korean (Hangul), Japanese (kana / romaji) and English words can be mixed.
// lang: L_Auto decides per word; forcing Japanese/English changes how Latin words are read.
inline std::vector<Syllable> parseLyrics (const std::string& utf8, int lang = L_Auto)
{
    using namespace detail;
    std::vector<Syllable> out;
    auto text = decodeUtf8 (utf8);
    for (auto& c : text)
    {
        if (c >= 0x30A1 && c <= 0x30F6) c -= 0x60;                         // katakana -> hiragana
        else if (c >= 0xFF41 && c <= 0xFF5A) c = c - 0xFF41 + 'a';         // full-width latin
        else if (c >= 0xFF21 && c <= 0xFF3A) c = c - 0xFF21 + 'a';
        else if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    }
    auto isLatin = [] (char32_t c) { return (c >= 'a' && c <= 'z') || c == '\''; };
    // Auto: a word that can only be English (not valid romaji) marks the lyric as English, and then
    // words that are both ("we", "go", "into", "beside") are read as English too. "la la pi" stays kana.
    bool englishContext = false;
    if (lang == L_Auto)
        for (size_t a = 0; a < text.size();)
        {
            if (! isLatin (text[a])) { ++a; continue; }
            size_t b = a; while (b < text.size() && isLatin (text[b])) ++b;
            if (! isRomajiToken (text.substr (a, b - a))) { englishContext = true; break; }
            a = b;
        }
    auto inDict = [] (const std::u32string& tok) {
        const auto& d = englishDictSlot();
        if (! d) return false;
        std::string w; for (auto ch : tok) w.push_back ((char) ch);
        return d->find (w) != d->end();
    };
    std::vector<int> link (0);
    size_t i = 0;
    while (i < text.size())
    {
        const char32_t c = text[i];
        if (c >= 0xAC00 && c <= 0xD7A3)
        {
            int lk = -1;
            out.push_back (hangulSyllable (c, lk));
            link.resize (out.size(), -1); link.back() = lk;
            ++i; continue;
        }
        if (isLatin (c))
        {
            size_t j = i; while (j < text.size() && isLatin (text[j])) ++j;
            const auto tok = text.substr (i, j - i);
            const bool romaji = lang == L_Japanese || (lang != L_English && isRomajiToken (tok) && ! (englishContext && inDict (tok)));
            if (romaji) japanese (tok, out);
            else
            {
                std::string w; for (auto ch : tok) if (ch != '\'') w.push_back ((char) ch); else w.push_back ('\'');
                englishWord (w, out);
            }
            link.resize (out.size(), -1);
            i = j; continue;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == ',' || c == '.' || c == '!' || c == '?' || c == 0x3000 || c == 0x3001 || c == 0x3002)
        { ++i; continue; }
        // kana and marks
        size_t j = i;
        while (j < text.size() && ! isLatin (text[j]) && ! (text[j] >= 0xAC00 && text[j] <= 0xD7A3) && text[j] != ' ') ++j;
        if (j == i) j = i + 1;
        {
            // particles: を is sung "o", a word-final へ is the direction particle "e"
            auto chunk = text.substr (i, j - i);
            const bool finalHe = chunk.size() > 1 && chunk.back() == 0x3078;
            for (auto& ch : chunk) if (ch == 0x3092) ch = 0x304A;
            if (finalHe) chunk.back() = 0x3048;
            japanese (chunk, out);
        }
        link.resize (out.size(), -1);
        i = j;
    }
    // Korean liaison: a final consonant moves to a following syllable that starts with a vowel (음악 -> 으막)
    for (size_t k = 0; k + 1 < out.size(); ++k)
    {
        if (k >= link.size() || link[k] == -1 || out[k].codas.empty()) continue;
        auto& nx = out[k + 1];
        if (nx.cons != C_None || ! nx.pre.empty()) continue;
        if (link[k] >= 0) nx.cons = link[k];
        out[k].codas.clear();
    }
    // Korean nasal assimilation: a stop final before n / m is sung nasal (빛나 -> 빈나, 목문 -> 몽문, 밥만 -> 밤만)
    for (size_t k = 0; k + 1 < out.size(); ++k)
    {
        if (k >= link.size() || link[k] == -1 || out[k].codas.empty()) continue;
        const int nc = out[k + 1].cons;
        auto& c = out[k].codas.back();
        if (nc == C_R && out[k + 1].pre.empty() && (c == C_K || c == C_T || c == C_P))   // 십리 -> 심니, 국립 -> 궁닙
        {
            out[k + 1].cons = C_N;
            if (c == C_K) c = C_NG; else if (c == C_T) c = C_N; else c = C_M;
            continue;
        }
        if ((nc != C_N && nc != C_M) || ! out[k + 1].pre.empty()) continue;
        if (c == C_K) c = C_NG; else if (c == C_T) c = C_N; else if (c == C_P) c = C_M;
    }
    return out;
}

inline std::string syllableKanaForVowel (int v) { return detail::approxKana (C_None, v); }
} // namespace mint::voice
