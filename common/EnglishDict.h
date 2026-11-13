// Mintleaf Audio - loads the embedded CMU pronouncing dictionary once per process
#pragma once
#include <juce_core/juce_core.h>
#include "VoiceData.h"
#include "../voice/Lyrics.h"

namespace mint
{
inline void ensureEnglishDictionary()
{
    static std::once_flag once;
    std::call_once (once, [] {
        juce::MemoryInputStream raw (VoiceData::cmudict_txt_gz, (size_t) VoiceData::cmudict_txt_gzSize, false);
        juce::GZIPDecompressorInputStream gz (&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
        const auto text = gz.readEntireStreamAsString();
        voice::setEnglishDictionary (text.toStdString());
    });
}
} // namespace mint
