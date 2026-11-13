// Mintleaf Audio - "talking instrument" phrase engine
// Talk : every new note picks the next syllable from a language / style bank, so continuous playing
//        sounds like natural singing / speech in that language (no lyrics needed)
// Pad  : the selected syllable is sung on every new note until another one is chosen
// Lyrics: typed lyrics (sequence)
#pragma once
#include "Lyrics.h"
#include <array>
#include <algorithm>
#include <mutex>

namespace mint::voice
{
enum PhraseMode { PM_Talk = 0, PM_Pad = 1, PM_Lyrics = 2 };
enum TalkStyle { TS_Lalapi = 0, TS_Speech = 1, TS_Soft = 2, TS_Scat = 3, TS_Count };
enum PhraseLang { PL_Japanese = 0, PL_Korean = 1, PL_English = 2, PL_Count };
static constexpr int kNumPads = 12;

inline int phraseLangToLyricLang (int pl) { return pl == PL_Korean ? L_Korean : (pl == PL_English ? L_English : L_Japanese); }

struct BankSyl
{
    Syllable syl;
    std::string label;   // what the UI shows (kana / hangul / English word)
};
struct BankWord { std::vector<BankSyl> syls; float weight = 1.0f; };

struct PhraseBank
{
    // pools[lang][style]: words (Lalapi / Soft pools hold one-syllable words)
    std::vector<BankWord> pools[PL_Count][TS_Count];
    BankSyl pads[PL_Count][kNumPads];
    BankSyl fallback;
};

namespace detail
{
    inline std::vector<std::string> splitUtf8Chars (const std::string& s)
    {
        std::vector<std::string> out;
        for (size_t i = 0; i < s.size();)
        {
            const unsigned char c = (unsigned char) s[i];
            const size_t n = c < 0x80 ? 1 : (c < 0xE0 ? 2 : (c < 0xF0 ? 3 : 4));
            if (c != ' ') out.push_back (s.substr (i, n));
            i += n;
        }
        return out;
    }

    // parse one word in a fixed language and attach display labels to its syllables
    inline BankWord makeWord (const std::string& text, int pl, float weight = 1.0f)
    {
        // "@kana|label": sing the kana, show the label (sounds without a dictionary spelling, e.g. English "mm")
        if (text.size() > 1 && text[0] == '@')
        {
            const auto bar = text.find ('|');
            auto w = makeWord (text.substr (1, bar - 1), PL_Japanese, weight);
            if (bar != std::string::npos) for (auto& b : w.syls) b.label = text.substr (bar + 1);
            return w;
        }
        BankWord w; w.weight = weight;
        const auto syls = parseLyrics (text, phraseLangToLyricLang (pl));
        const auto chars = splitUtf8Chars (text);
        for (size_t i = 0; i < syls.size(); ++i)
        {
            BankSyl b; b.syl = syls[i];
            if (pl == PL_Korean && chars.size() == syls.size()) b.label = chars[i];
            else if (pl == PL_Japanese) b.label = syls[i].kana.empty() ? syls[i].romaji : syls[i].kana;
            else b.label = syls.size() == 1 ? text : syls[i].romaji;
            w.syls.push_back (std::move (b));
        }
        if (pl == PL_English && syls.size() > 1)   // show the whole word, syllable after syllable
            for (auto& b : w.syls) b.label = text + "  (" + b.syl.romaji + ")";
        return w;
    }

    struct W { const char* text; float weight; };

    inline void addPool (std::vector<BankWord>& pool, int pl, std::initializer_list<W> words)
    {
        for (const auto& w : words)
        {
            auto bw = makeWord (w.text, pl, w.weight);
            if (! bw.syls.empty()) pool.push_back (std::move (bw));
        }
    }


    // ---- Speech: phrase chunks (noun + particle, short expressions) so Talk sounds like real sentences
    inline bool hangulHasFinal (const std::string& utf8)
    {
        const auto t = decodeUtf8 (utf8);
        if (t.empty()) return false;
        const char32_t c = t.back();
        return c >= 0xAC00 && c <= 0xD7A3 && (c - 0xAC00) % 28 != 0;
    }

    inline void addSpeechKO (std::vector<BankWord>& pool)
    {
        static const char* nouns[] = { "하늘", "바람", "노래", "우리", "너", "나", "별", "꿈", "마음", "오늘", "내일", "눈물", "미소",
                                       "시간", "여기", "사랑", "친구", "바다", "구름", "달", "세상", "얼굴", "기억", "그대", "노을" };
        static const char* withFinal[] = { "을", "이", "은", "에", "도", "이야" };
        static const char* noFinal[]   = { "를", "가", "는", "에", "도", "야" };
        for (auto* n : nouns)
        {
            const std::string nn = n;
            addPool (pool, PL_Korean, { { n, 0.55f } });
            const bool fin = hangulHasFinal (nn);
            for (int i = 0; i < 6; ++i)
                pool.push_back (makeWord (nn + (fin ? withFinal[i] : noFinal[i]), PL_Korean, i < 3 ? 0.22f : 0.12f));
        }
        addPool (pool, PL_Korean, {
            { "가자", 1 }, { "좋아", 1 }, { "날아가", 0.8f }, { "노래해", 1 }, { "빛나", 0.8f }, { "웃어", 0.8f }, { "기다려", 0.6f },
            { "보고 싶어", 0.6f }, { "괜찮아", 0.7f }, { "함께해", 0.7f }, { "사랑해", 0.8f }, { "그래", 0.8f }, { "정말", 0.6f },
            { "다시", 0.8f }, { "언제나", 0.6f }, { "같이", 0.8f }, { "지금", 0.8f }, { "멀리", 0.6f }, { "안녕", 0.6f }, { "고마워", 0.6f },
            { "들려", 0.6f }, { "불러 줘", 0.6f }, { "아름다워", 0.5f }, { "영원히", 0.5f }, { "나의 노래", 0.6f }, { "너에게", 0.7f },
            { "흘러가", 0.6f }, { "어디로", 0.5f }, { "그리워", 0.5f } });
    }

    inline void addSpeechJA (std::vector<BankWord>& pool)
    {
        static const char* nouns[] = { "ひかり", "そら", "ゆめ", "こころ", "きみ", "ぼく", "ほし", "うた", "かぜ", "はな", "よる", "まち",
                                       "みらい", "あした", "いま", "こえ", "せかい", "なみだ", "えがお", "わたし" };
        static const char* parts[] = { "の", "に", "を", "が", "わ", "と", "も", "で" };
        for (auto* n : nouns)
        {
            const std::string nn = n;
            addPool (pool, PL_Japanese, { { n, 0.5f } });
            for (int i = 0; i < 8; ++i) pool.push_back (makeWord (nn + parts[i], PL_Japanese, i < 4 ? 0.16f : 0.08f));
        }
        addPool (pool, PL_Japanese, {
            { "うたおう", 1 }, { "いこう", 1 }, { "とんで", 0.8f }, { "わらって", 0.8f }, { "まってて", 0.6f }, { "だいすき", 0.7f },
            { "ありがとう", 0.6f }, { "きらきら", 0.6f }, { "ずっと", 0.8f }, { "いつも", 0.8f }, { "また", 0.7f }, { "ね", 0.8f },
            { "よ", 0.6f }, { "ほら", 0.7f }, { "もう", 0.6f }, { "いっしょに", 0.8f }, { "とどけ", 0.6f }, { "かがやく", 0.6f },
            { "きこえる", 0.6f }, { "だよ", 0.5f }, { "なんで", 0.4f }, { "ふわふわ", 0.4f } });
    }

    inline void addSpeechEN (std::vector<BankWord>& pool)
    {
        static const char* nouns[] = { "sky", "dream", "star", "sun", "home", "way", "day", "song", "eyes", "name", "rain", "sea", "smile", "soul" };
        static const char* dets[] = { "the", "my", "your", "our" };
        for (auto* n : nouns)
        {
            addPool (pool, PL_English, { { n, 0.35f } });
            for (int i = 0; i < 4; ++i) pool.push_back (makeWord (std::string (dets[i]) + " " + n, PL_English, i < 2 ? 0.3f : 0.15f));
        }
        addPool (pool, PL_English, {
            { "oh", 1 }, { "yeah", 0.8f }, { "baby", 0.6f }, { "fly away", 0.8f }, { "hold on", 0.6f }, { "I know", 0.8f },
            { "we can go", 0.7f }, { "say my name", 0.5f }, { "feel alive", 0.6f }, { "tonight", 0.6f }, { "forever", 0.6f }, { "together", 0.6f },
            { "dancing", 0.5f }, { "calling you", 0.6f }, { "come on", 0.7f }, { "let it shine", 0.5f }, { "all the time", 0.5f },
            { "with you", 0.8f }, { "for me", 0.6f }, { "I love you", 0.6f }, { "right now", 0.6f }, { "you and me", 0.7f },
            { "so high", 0.6f }, { "in the rain", 0.5f }, { "all I need", 0.5f }, { "far away", 0.6f }, { "hello", 0.5f } });
    }

    inline PhraseBank buildBank()
    {
        PhraseBank b;
        // ---------------- Japanese
        addPool (b.pools[PL_Japanese][TS_Lalapi], PL_Japanese, {
            { "ら", 3.0f }, { "ぴ", 3.0f }, { "る", 2.0f }, { "り", 2.0f }, { "ぱ", 1.5f }, { "ぽ", 1.0f }, { "にゃ", 1.0f },
            { "な", 1.2f }, { "み", 1.0f }, { "ぷ", 0.8f }, { "れ", 0.8f }, { "ろ", 0.8f }, { "ぺ", 0.6f } });
        addSpeechJA (b.pools[PL_Japanese][TS_Speech]);
        addPool (b.pools[PL_Japanese][TS_Soft], PL_Japanese, {
            { "う", 2.0f }, { "ん", 2.0f }, { "む", 1.0f }, { "ふ", 0.8f }, { "お", 1.2f }, { "あ", 1.0f }, { "る", 0.8f }, { "の", 0.6f }, { "ら", 0.6f } });
        addPool (b.pools[PL_Japanese][TS_Scat], PL_Japanese, {
            { "du bi", 1 }, { "ba da", 1 }, { "shu bi du", 1 }, { "da ba", 1 }, { "di du", 0.8f }, { "du wa", 1 }, { "ba", 0.8f },
            { "bo", 0.6f }, { "du du", 0.8f }, { "pa pa", 0.6f }, { "bi ba", 0.6f } });
        // ---------------- Korean
        addPool (b.pools[PL_Korean][TS_Lalapi], PL_Korean, {
            { "라", 3.0f }, { "피", 2.5f }, { "삐", 1.2f }, { "루", 1.5f }, { "리", 1.5f }, { "뽀", 1.0f }, { "파", 1.2f },
            { "뿌", 0.8f }, { "냐", 1.0f }, { "나", 1.0f }, { "미", 0.8f }, { "로", 0.8f }, { "레", 0.6f }, { "야", 0.6f } });
        addSpeechKO (b.pools[PL_Korean][TS_Speech]);
        addPool (b.pools[PL_Korean][TS_Soft], PL_Korean, {
            { "우", 2.0f }, { "음", 2.0f }, { "무", 1.0f }, { "후", 0.8f }, { "오", 1.2f }, { "아", 1.0f }, { "루", 0.8f }, { "노", 0.6f }, { "라", 0.6f } });
        addPool (b.pools[PL_Korean][TS_Scat], PL_Korean, {
            { "두비", 1 }, { "바다", 1 }, { "슈비두", 1 }, { "다바", 1 }, { "디두", 0.8f }, { "두와", 1 }, { "밥", 0.6f }, { "뚜뚜", 0.8f },
            { "바", 0.8f }, { "빠빠", 0.6f }, { "비바", 0.6f } });
        // ---------------- English
        addPool (b.pools[PL_English][TS_Lalapi], PL_English, {
            { "la", 3.0f }, { "pee", 2.5f }, { "loo", 1.5f }, { "lee", 1.5f }, { "pa", 1.2f }, { "poo", 0.8f }, { "bee", 0.8f },
            { "na", 1.0f }, { "me", 0.8f }, { "dee", 0.8f }, { "lay", 0.8f }, { "low", 0.8f }, { "yay", 0.6f } });
        addSpeechEN (b.pools[PL_English][TS_Speech]);
        addPool (b.pools[PL_English][TS_Soft], PL_English, {
            { "ooh", 2.0f }, { "@ん|mm", 2.0f }, { "oh", 1.2f }, { "ah", 1.0f },  { "loo", 0.8f }, { "no", 0.6f }, { "la", 0.6f } });
        addPool (b.pools[PL_English][TS_Scat], PL_English, {
            { "doo bee", 1 }, { "bah dah", 1 }, { "shoo bee doo", 1 }, { "dah bah", 1 }, { "dee doo", 0.8f }, { "doo wah", 1 }, { "bop", 0.8f },
            { "bah", 0.6f }, { "doo doo", 0.8f }, { "skee", 0.4f }, { "bee bop", 0.6f } });

        // pads: the same slot means a similar sound in every language
        static const char* padText[PL_Count][kNumPads] = {
            { "ら", "り", "る", "ぴ", "ぱ", "な", "にゃ", "ま", "ど", "あ", "う", "ん" },
            { "라", "리", "루", "피", "파", "나", "냐", "마", "도", "아", "우", "음" },
            { "la", "lee", "loo", "pee", "pa", "na", "hey", "ma", "doo", "ah", "ooh", "@ん|mm" } };
        for (int l = 0; l < PL_Count; ++l)
            for (int i = 0; i < kNumPads; ++i)
            {
                auto w = makeWord (padText[l][i], l);
                if (! w.syls.empty()) b.pads[l][i] = w.syls.front();
                const std::string t = padText[l][i];
                b.pads[l][i].label = t[0] == '@' ? t.substr (t.find ('|') + 1) : t;
            }
        b.fallback = b.pads[PL_Japanese][0];
        return b;
    }
} // namespace detail

// Build once (call from the message thread at startup, after the English dictionary is loaded)
inline const PhraseBank& phraseBank()
{
    static const PhraseBank bank = detail::buildBank();
    return bank;
}

inline const char* padLabelUtf8 (int lang, int pad) { return phraseBank().pads[std::clamp (lang, 0, PL_Count - 1)][std::clamp (pad, 0, kNumPads - 1)].label.c_str(); }

//==============================================================================
// Real-time syllable chooser (no allocation): continuous playing -> natural, varied syllables
class Babbler
{
public:
    void reset() { word = nullptr; wordPos = 0; runLeft = 0; cur = nullptr; }

    // key / prevKey: MIDI pitch of this and the previous note; phraseStart: first note after a pause
    const BankSyl& next (int lang, int style, int key, int prevKey, bool phraseStart)
    {
        const auto& bank = phraseBank();
        lang = std::clamp (lang, 0, PL_Count - 1); style = std::clamp (style, 0, TS_Count - 1);
        const auto& pool = bank.pools[lang][style];
        if (pool.empty()) return bank.fallback;
        if (lang != lastLang || style != lastStyle) { reset(); lastLang = lang; lastStyle = style; }

        if (style == TS_Lalapi || style == TS_Soft)
        {
            // runs of the same syllable ("la la la, pi pi pi"), pitch aware: rising lines lean to i / e
            if (phraseStart || runLeft <= 0 || cur == nullptr)
            {
                const int dir = prevKey < 0 ? 0 : (key > prevKey ? 1 : (key < prevKey ? -1 : 0));
                cur = &pickWeighted (pool, [dir, this] (const BankWord& w) {
                    if (cur != nullptr && &w.syls.front() == cur) return 0.15f;     // rarely repeat right after a run
                    const int v = w.syls.front().syl.vowel;
                    const bool front = v == V_I || v == V_E;
                    return dir > 0 ? (front ? 2.2f : 0.8f) : (dir < 0 ? (front ? 0.6f : 1.4f) : 1.0f);
                }).syls.front();
                if (style == TS_Lalapi) { const float r = rng(); runLeft = r < 0.3f ? 1 : (r < 0.7f ? 2 : 3); }
                else runLeft = 2 + (int) (rng() * 3.0f);
            }
            --runLeft;
            if (key == prevKey) samePitchRun++; else samePitchRun = 0;
            if (samePitchRun >= 2) runLeft = 0;   // on repeated notes of one pitch change syllable soon
            return *cur;
        }
        // word based: speech / scat
        if (phraseStart || word == nullptr || wordPos >= (int) word->syls.size())
        {
            const BankWord* prev = word;
            const bool prevClosed = cur != nullptr && ! phraseStart && ! cur->syl.codas.empty();
            word = &pickWeighted (pool, [prev, prevClosed, this] (const BankWord& w) {
                for (auto* r : recent) if (r == &w) return 0.05f;
                if (&w == prev) return 0.02f;
                const auto& first = w.syls.front().syl;
                const bool vowelStart = first.cons == C_None && first.pre.empty();
                return prevClosed && vowelStart ? 0.15f : 1.0f;
            });
            recent[recentPos] = word; recentPos = (recentPos + 1) % (int) recent.size();
            wordPos = 0;
        }
        cur = &word->syls[(size_t) wordPos++];
        return *cur;
    }

    const BankSyl* current() const { return cur; }

private:
    template <typename F>
    const BankWord& pickWeighted (const std::vector<BankWord>& pool, F&& factor)
    {
        float total = 0.0f;
        for (const auto& w : pool) total += w.weight * factor (w);
        float r = rng() * total;
        for (const auto& w : pool) { r -= w.weight * factor (w); if (r <= 0.0f) return w; }
        return pool.back();
    }
    float rng() { state = state * 1664525u + 1013904223u; return (float) (state >> 8) / 16777216.0f; }

    const BankWord* word = nullptr;
    const BankSyl* cur = nullptr;
    int wordPos = 0, runLeft = 0, lastLang = -1, lastStyle = -1, samePitchRun = 0;
    std::array<const BankWord*, 6> recent {};
    int recentPos = 0;
    uint32_t state = 0x2545F491u;
};
} // namespace mint::voice
