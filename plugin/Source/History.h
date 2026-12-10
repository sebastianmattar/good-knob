#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <map>
#include <vector>

// Undo and redo of the settings changed in the plugin window. A change is recorded from its
// parameter gesture (a knob drag, a double click, a typed value, an arrow key, a switch), so
// host automation and the host's own controls, which don't make gestures here, are not.
// Changes to the same control less than a second apart are one step. Message thread only,
// except clearLater().
class SettingsHistory final : private juce::AudioProcessorParameter::Listener
{
public:
    template <typename Ids>
    SettingsHistory (juce::AudioProcessorValueTreeState& state, const Ids& ids, std::initializer_list<const char*> more = {})
    {
        for (auto* id : ids) watch (state, id);
        for (auto* id : more) watch (state, id);
    }
    ~SettingsHistory() override
    {
        for (auto& [index, p] : watched) p->removeListener (this);
    }

    // While the processor changes parameters itself (an A/B switch), nothing is recorded.
    class Replaying
    {
    public:
        explicit Replaying (SettingsHistory& h) : history (h), was (h.replaying) { h.replaying = true; }
        ~Replaying() { history.replaying = was; }
    private:
        SettingsHistory& history;
        const bool was;
        JUCE_DECLARE_NON_COPYABLE (Replaying)
    };

    // An action that isn't one parameter's change (an A/B switch or copy): done now, as one step.
    void perform (std::unique_ptr<juce::UndoableAction> action, const juce::String& name)
    {
        prepare();
        const Replaying r (*this);
        undoManager.beginNewTransaction (name);
        undoManager.perform (action.release());
        last = nullptr;
    }

    bool canUndo() { prepare(); return undoManager.canUndo(); }
    bool canRedo() { prepare(); return undoManager.canRedo(); }
    juce::String undoName() { prepare(); return undoManager.getUndoDescription(); }
    juce::String redoName() { prepare(); return undoManager.getRedoDescription(); }
    void undo() { prepare(); const Replaying r (*this); undoManager.undo(); last = nullptr; }
    void redo() { prepare(); const Replaying r (*this); undoManager.redo(); last = nullptr; }

    // From any thread (a host loading a state): the history no longer applies.
    void clearLater() { stale.store (true); }

private:
    void watch (juce::AudioProcessorValueTreeState& state, const char* id)
    {
        if (auto* p = state.getParameter (id))
        {
            p->addListener (this);
            watched[p->getParameterIndex()] = p;
        }
    }

    // One control's change, replayed as a gesture so the host records it like a move of the control.
    struct Change final : juce::UndoableAction
    {
        Change (juce::AudioProcessorParameter& p, float from, float to) : param (p), before (from), after (to) {}
        bool perform() override { set (after); return true; }
        bool undo() override { set (before); return true; }
        UndoableAction* createCoalescedAction (UndoableAction* next) override
        {
            if (auto* c = dynamic_cast<Change*> (next); c != nullptr && &c->param == &param)
                return new Change (param, before, c->after);
            return nullptr;
        }
        void set (float v)
        {
            if (juce::approximatelyEqual (param.getValue(), v)) return;
            param.beginChangeGesture();
            param.setValueNotifyingHost (v);
            param.endChangeGesture();
        }
        juce::AudioProcessorParameter& param;
        const float before, after;   // normalised
    };

    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int index, bool starting) override
    {
        // the window's gestures come on the message thread; anything else isn't the window's
        if (replaying || ! juce::MessageManager::existsAndIsCurrentThread()) return;
        const auto found = watched.find (index);
        if (found == watched.end()) return;
        auto* p = found->second;
        if (starting) { startValue[p] = p->getValue(); return; }

        const auto start = startValue.find (p);
        if (start == startValue.end()) return;
        const float from = start->second, to = p->getValue();
        startValue.erase (start);
        if (juce::approximatelyEqual (from, to)) return;

        prepare();
        const Replaying r (*this);
        const auto now = juce::Time::getMillisecondCounter();
        const bool sameStep = last == p && now - lastTime < 1000 && ! undoManager.canRedo();
        if (! sameStep) undoManager.beginNewTransaction (p->getName (64));
        undoManager.perform (new Change (*p, from, to));
        last = p;
        lastTime = now;
    }

    void prepare()
    {
        if (stale.exchange (false))
        {
            undoManager.clearUndoHistory();
            startValue.clear();
            last = nullptr;
        }
    }

    juce::UndoManager undoManager;
    std::map<int, juce::AudioProcessorParameter*> watched;   // by parameter index
    std::map<juce::AudioProcessorParameter*, float> startValue;
    juce::AudioProcessorParameter* last = nullptr;
    juce::uint32 lastTime = 0;
    bool replaying = false;
    std::atomic<bool> stale { false };
};
