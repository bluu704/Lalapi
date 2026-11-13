// Mintleaf Audio - preset manager (factory + user presets, import/export)
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace mint
{
struct FactoryPreset
{
    juce::String name, category;
    std::vector<std::pair<juce::String, float>> values;           // real (denormalised) values
    std::vector<std::pair<juce::String, juce::String>> props {};  // extra state properties (e.g. lyrics)
};

class PresetManager : public juce::ChangeBroadcaster,
                      private juce::ValueTree::Listener
{
public:
    struct Entry
    {
        juce::String name, category;
        bool factory = true;
        int factoryIndex = -1;
        juce::File file;
    };

    static constexpr const char* extension = ".mintpreset";

    PresetManager (juce::AudioProcessorValueTreeState& state, const juce::String& pluginName,
                   std::vector<FactoryPreset> factoryPresets, juce::StringArray machineLocalProps = {})
        : apvts (state), plugin (pluginName), factory (std::move (factoryPresets)), localProps (machineLocalProps)
    {
        defaultState = apvts.copyState();
        refresh();
        apvts.state.addListener (this);
    }

    ~PresetManager() override { apvts.state.removeListener (this); }

    juce::File userFolder() const
    {
        auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                     .getChildFile ("Mintleaf Audio").getChildFile (plugin).getChildFile ("Presets");
        f.createDirectory();
        return f;
    }

    void refresh()
    {
        entries.clear();
        for (int i = 0; i < (int) factory.size(); ++i)
            entries.add ({ factory[(size_t) i].name, factory[(size_t) i].category, true, i, {} });
        auto files = userFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension);
        files.sort();
        for (auto& f : files)
            entries.add ({ f.getFileNameWithoutExtension(), "User", false, -1, f });
        sendChangeMessage();
    }

    const juce::Array<Entry>& getEntries() const { return entries; }
    int getCurrentIndex() const { return currentIndex; }
    juce::String getCurrentName() const { return currentName; }
    bool isDirty() const { return dirty; }

    void loadInit()
    {
        applyState (defaultState.createCopy());
        currentIndex = -1; currentName = "Init"; dirty = false;
        sendChangeMessage();
    }

    void loadEntry (int index)
    {
        if (! juce::isPositiveAndBelow (index, entries.size())) return;
        const auto& e = entries.getReference (index);
        if (e.factory)
        {
            auto st = defaultState.createCopy();
            const auto& fp = factory[(size_t) e.factoryIndex];
            for (auto& [id, v] : fp.values)
            {
                auto child = st.getChildWithProperty ("id", id);
                if (child.isValid()) child.setProperty ("value", v, nullptr);
                else jassertfalse; // unknown parameter id in factory preset
            }
            for (auto& [k, v] : fp.props) st.setProperty (k, v, nullptr);
            applyState (st);
        }
        else
        {
            auto xml = juce::XmlDocument::parse (e.file);
            if (xml == nullptr) return;
            auto st = stateFromPresetXml (*xml);
            if (! st.isValid()) return;
            applyState (st);
        }
        currentIndex = index; currentName = e.name; dirty = false;
        sendChangeMessage();
    }

    void next() { if (entries.isEmpty()) return; loadEntry ((currentIndex + 1 + entries.size()) % entries.size()); }
    void prev() { if (entries.isEmpty()) return; loadEntry ((currentIndex - 1 + entries.size()) % entries.size()); }

    bool saveUser (const juce::String& rawName)
    {
        auto name = juce::File::createLegalFileName (rawName.trim());
        if (name.isEmpty()) return false;
        auto file = userFolder().getChildFile (name + extension);
        if (! writePresetFile (file, name)) return false;
        refresh();
        selectByFile (file, name);
        return true;
    }

    bool exportTo (juce::File file)
    {
        if (! file.hasFileExtension (extension)) file = file.withFileExtension (extension);
        return writePresetFile (file, currentName);
    }

    // Copies the file into the user folder and loads it. Returns error message or empty string.
    juce::String importFile (const juce::File& file)
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr || ! xml->hasTagName ("MintleafPreset")) return "Not a valid Mintleaf preset file.";
        if (xml->getStringAttribute ("plugin") != plugin)
            return "This preset belongs to \"" + xml->getStringAttribute ("plugin") + "\", not " + plugin + ".";
        auto name = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
        auto dest = userFolder().getChildFile (juce::File::createLegalFileName (name) + extension);
        if (dest != file) { dest.deleteFile(); file.copyFileTo (dest); }
        refresh();
        selectByFile (dest, name);
        return {};
    }

    bool deleteCurrentUser()
    {
        if (! juce::isPositiveAndBelow (currentIndex, entries.size())) return false;
        auto e = entries[currentIndex];
        if (e.factory) return false;
        e.file.deleteFile();
        refresh();
        currentIndex = -1; currentName = "Init";
        sendChangeMessage();
        return true;
    }

    bool currentIsUser() const
    {
        return juce::isPositiveAndBelow (currentIndex, entries.size()) && ! entries.getReference (currentIndex).factory;
    }

    // Restore name after host state recall
    void setCurrentNameFromState (const juce::String& name)
    {
        currentName = name.isEmpty() ? "Init" : name;
        currentIndex = -1;
        for (int i = 0; i < entries.size(); ++i)
            if (entries.getReference (i).name == currentName) { currentIndex = i; break; }
        dirty = false;
        sendChangeMessage();
    }

private:
    void selectByFile (const juce::File& f, const juce::String& name)
    {
        for (int i = 0; i < entries.size(); ++i)
            if (! entries.getReference (i).factory && entries.getReference (i).file == f) { loadEntry (i); return; }
        currentName = name;
    }

    bool writePresetFile (const juce::File& file, const juce::String& name)
    {
        auto st = apvts.copyState();
        for (auto& p : localProps) st.removeProperty (p, nullptr);
        st.removeProperty ("presetName", nullptr);
        juce::XmlElement root ("MintleafPreset");
        root.setAttribute ("plugin", plugin);
        root.setAttribute ("name", name);
        root.setAttribute ("version", 1);
        if (auto x = st.createXml()) root.addChildElement (x.release());
        return root.writeTo (file);
    }

    juce::ValueTree stateFromPresetXml (const juce::XmlElement& xml)
    {
        if (! xml.hasTagName ("MintleafPreset")) return {};
        auto* inner = xml.getChildByName (apvts.state.getType());
        if (inner == nullptr) return {};
        auto loaded = juce::ValueTree::fromXml (*inner);
        // start from defaults so missing params get default values
        auto st = defaultState.createCopy();
        for (int i = 0; i < loaded.getNumChildren(); ++i)
        {
            auto c = loaded.getChild (i);
            auto dst = st.getChildWithProperty ("id", c["id"]);
            if (dst.isValid()) dst.setProperty ("value", c["value"], nullptr);
        }
        for (int i = 0; i < loaded.getNumProperties(); ++i)
        {
            auto key = loaded.getPropertyName (i);
            st.setProperty (key, loaded[key], nullptr);
        }
        return st;
    }

    void applyState (juce::ValueTree st)
    {
        // keep machine-local properties (e.g. voicebank folder)
        for (auto& p : localProps)
            if (apvts.state.hasProperty (p) && ! st.hasProperty (p))
                st.setProperty (p, apvts.state[p], nullptr);
        suppress = true;
        apvts.replaceState (st);
        suppress = false;
        lastLoadMs = juce::Time::getMillisecondCounter();
        if (onStateLoaded) onStateLoaded();
    }

    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id) override
    {
        if (suppress || id.toString() == "presetName" || localProps.contains (id.toString())) return;
        if (juce::Time::getMillisecondCounter() - lastLoadMs < 400) return; // param->tree echo after load
        if (! dirty) { dirty = true; sendChangeMessage(); }
    }

public:
    std::function<void()> onStateLoaded;

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String plugin;
    std::vector<FactoryPreset> factory;
    juce::StringArray localProps;
    juce::ValueTree defaultState;
    juce::Array<Entry> entries;
    int currentIndex = -1;
    juce::String currentName { "Init" };
    bool dirty = false, suppress = false;
    juce::uint32 lastLoadMs = 0;
};
} // namespace mint
