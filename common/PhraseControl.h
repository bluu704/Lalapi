// Mintleaf Audio - phrase selection shared by the singing plugins:
// mode (Talk / Pad / Lyrics), language, talk style, pad, and MIDI keyswitches that change them per note.
//
// Keyswitches (when "Keyswitches" is on, these keys do not sound):
//   C0..B0  (MIDI 12-23) : pads 1-12 (switches to Pad mode)
//   C-1     (MIDI 0)     : Talk mode         D-1 (MIDI 2) : Lyrics mode
//   E-1     (MIDI 4)     : Japanese          F-1 (MIDI 5) : Korean          G-1 (MIDI 7) : English
#pragma once
#include "Params.h"
#include "../voice/Phrase.h"

namespace mint
{
class PhraseControl : private juce::AsyncUpdater
{
public:
    static constexpr int kKeyswitchTop = 24;   // keys below C1 are keyswitches

    static void addParams (params::Layout& l, int defaultStyle = voice::TS_Lalapi)
    {
        params::addChoice (l, "phr_mode", "Phrase Mode", { "Talk", "Pad", "Lyrics" }, voice::PM_Talk);
        params::addChoice (l, "phr_lang", "Language", { "Japanese", "Korean", "English" }, voice::PL_Japanese);
        params::addChoice (l, "phr_style", "Talk Style", { "Lalapi (cute)", "Speech", "Soft Hum", "Scat" }, defaultStyle);
        params::addInt (l, "phr_pad", "Pad", 1, voice::kNumPads, 1);
        params::addBool (l, "ks_on", "Keyswitches", true);
    }

    void attach (juce::AudioProcessorValueTreeState& s)
    {
        apvts = &s;
        pMode.bind (s, "phr_mode"); pLang.bind (s, "phr_lang"); pStyle.bind (s, "phr_style"); pPad.bind (s, "phr_pad"); pKs.bind (s, "ks_on");
        readParams (true);
    }
    ~PhraseControl() override { cancelPendingUpdate(); }

    // audio thread, once per block: follow parameter changes (keyswitch changes stay until the host value moves)
    void readParams (bool force = false)
    {
        auto follow = [force] (int v, int& last, int& cur) { if (force || v != last) { last = v; cur = v; } };
        follow (pMode.i(), lastMode, mode);
        follow (pLang.i(), lastLang, lang);
        follow (pStyle.i(), lastStyle, style);
        follow (pPad.i() - 1, lastPad, pad);
    }

    // audio thread: returns true if the note was a keyswitch (and must not sound)
    bool handleNote (const juce::MidiMessage& m)
    {
        if (! pKs.on() || ! (m.isNoteOn() || m.isNoteOff())) return false;
        const int k = m.getNoteNumber();
        if (k >= kKeyswitchTop) return false;
        if (m.isNoteOff()) return true;
        if (k >= 12) { pad = k - 12; mode = voice::PM_Pad; }
        else if (k == 0) mode = voice::PM_Talk;
        else if (k == 2) mode = voice::PM_Lyrics;
        else if (k == 4) lang = voice::PL_Japanese;
        else if (k == 5) lang = voice::PL_Korean;
        else if (k == 7) lang = voice::PL_English;
        else return true;
        pending.store (true);
        triggerAsyncUpdate();
        return true;
    }

    template <typename P> void apply (P& p) const { p.phraseMode = mode; p.lang = lang; p.talkStyle = style; p.pad = pad; }

    int mode = 0, lang = 0, style = 0, pad = 0;

private:
    // message thread: show keyswitch changes on the host parameters / UI
    void handleAsyncUpdate() override
    {
        if (! pending.exchange (false) || apvts == nullptr) return;
        auto set = [this] (const char* id, float v) {
            if (auto* prm = apvts->getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        };
        const int m = mode, l = lang, pd = pad;
        lastMode = m; lastLang = l; lastPad = pd;     // already applied on the audio side
        set ("phr_mode", (float) m); set ("phr_lang", (float) l); set ("phr_pad", (float) (pd + 1));
    }

    juce::AudioProcessorValueTreeState* apvts = nullptr;
    params::P pMode, pLang, pStyle, pPad, pKs;
    int lastMode = -1, lastLang = -1, lastStyle = -1, lastPad = -1;
    std::atomic<bool> pending { false };
};
} // namespace mint
