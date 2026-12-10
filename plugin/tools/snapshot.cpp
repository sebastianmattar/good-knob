// Renders Good Knob's editor offscreen to PNG, one file per state, so the window can be
// checked without a host or a screen capture. Usage: gksnap <outDir>
//
// The script runs on a thread of its own and hands each step to the message thread, which runs
// the window's timers in between, as in a host: the plugin is built without modal loops, so
// the message loop can't be run from inside a step.
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <thread>

namespace
{
struct Feed   // representative meter activity, re-fed every few milliseconds like the audio thread would
{
    float inDb = -9.0f, outDb = -1.4f, gr[3] { 2.2f, 3.6f, 1.1f }, lim = 1.8f, lufs = -9.4f, truePeak = -0.6f, match = 0.0f;
    float inLufs = -12.4f, inIntegrated = -13.1f, outIntegrated = -10.2f;
    void apply (GoodKnobProcessor& p) const
    {
        p.meters.outLufs = lufs;
        p.meters.inLufs = inLufs;
        p.meters.inIntegrated = inIntegrated;
        p.meters.outIntegrated = outIntegrated;
        p.meters.outTruePeak = juce::Decibels::decibelsToGain (truePeak);
        p.meters.matchDb = match;
        p.meters.inPeak[0] = juce::Decibels::decibelsToGain (inDb);
        p.meters.inPeak[1] = juce::Decibels::decibelsToGain (inDb - 1.7f);
        p.meters.outPeak[0] = juce::Decibels::decibelsToGain (outDb);
        p.meters.outPeak[1] = juce::Decibels::decibelsToGain (outDb - 0.8f);
        p.meters.grLow = gr[0]; p.meters.grMid = gr[1]; p.meters.grHigh = gr[2]; p.meters.grLimiter = lim;
    }
};

// A step on the message thread; the script waits for it.
template <typename Step>
void ui (Step&& step)
{
    juce::MessageManager::callSync (std::forward<Step> (step));
}

// Lets the window run for `ms`, the meters fed every 5 ms as the audio thread would.
void pump (GoodKnobProcessor& p, const Feed& f, int ms = 300)
{
    for (int t = 0; t < ms; t += 5)
    {
        f.apply (p);
        juce::Thread::sleep (5);
    }
}

void setParam (GoodKnobProcessor& p, const char* id, float plain)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

juce::Component* findByTitle (juce::Component& root, const juce::String& title)
{
    if (root.getTitle() == title) return &root;
    for (auto* c : root.getChildren())
        if (auto* f = findByTitle (*c, title)) return f;
    return nullptr;
}

void hover (juce::Component& content, juce::Point<float> at)
{
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    juce::MouseEvent e (src, at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &content, &content, now, at, now, 0, false);
    content.mouseMove (e);
}

// Shows the tooltip of the control titled `title`, as the window's tooltip window would after
// the hover delay. Saved straight after, since the tooltip window hides it again once its timer
// sees the mouse elsewhere.
void showTip (juce::Component& content, const juce::String& title)
{
    auto* target = findByTitle (content, title);
    auto* client = dynamic_cast<juce::SettableTooltipClient*> (target);
    for (auto* c : content.getChildren())
        if (auto* tip = dynamic_cast<juce::TooltipWindow*> (c); tip != nullptr && client != nullptr)
            tip->displayTip (target->localPointToGlobal (target->getLocalBounds().getCentre().translated (10, 4)), client->getTooltip());
}

void hideTips (juce::Component& content)
{
    for (auto* c : content.getChildren())
        if (auto* tip = dynamic_cast<juce::TooltipWindow*> (c)) tip->hideTip();
}

void save (juce::Component& c, const juce::File& f, float scale)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
    std::cout << f.getFullPathName() << "  " << img.getWidth() << "x" << img.getHeight() << "\n";
}

void script (const juce::File& dir)
{
    std::unique_ptr<GoodKnobProcessor> owner;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    juce::Component* content = nullptr;
    const Feed feed;

    ui ([&]
    {
        owner = std::make_unique<GoodKnobProcessor>();
        auto& proc = *owner;
        // The meters from real processing (not the fed values below): loud noise through each
        // limiter mode must show gain reduction on all four bars.
        for (const char* mode : { "Fitted", "Clean" })
        {
            setParam (proc, params::limiterMode, juce::String (mode) == "Clean" ? 1.0f : 0.0f);
            setParam (proc, params::limiterDrive, 12.0f);
            proc.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            juce::Random rng (1);
            float peak[4] {};
            for (int block = 0; block < 94; ++block)   // 1 s
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 512; ++i) buf.setSample (ch, i, 0.5f * (rng.nextFloat() * 2.0f - 1.0f));
                proc.processBlock (buf, midi);
                std::atomic<float>* m[] = { &proc.meters.grLow, &proc.meters.grMid, &proc.meters.grHigh, &proc.meters.grLimiter };
                for (int k = 0; k < 4; ++k) peak[k] = juce::jmax (peak[k], m[k]->exchange (0.0f));
            }
            std::cout << "meters, real audio, " << mode << " limiter: low " << peak[0] << " mid " << peak[1]
                      << " high " << peak[2] << " limiter " << peak[3] << " dB\n";
        }
        setParam (proc, params::limiterMode, 0.0f);
        setParam (proc, params::limiterDrive, 5.0f);
        ed.reset (proc.createEditor());
        content = ed->getChildComponent (0);
    });
    auto& proc = *owner;

    // Resting window with signal, at 1x and on a 2x display.
    pump (proc, feed);
    ui ([&]
    {
        save (*ed, dir.getChildFile ("window-1x.png"), 1.0f);
        save (*ed, dir.getChildFile ("window-2x.png"), 2.0f);
        hover (*content, { 470.0f, 300.0f });   // hovering the Character board
    });
    pump (proc, feed, 60);
    ui ([&]
    {
        save (*ed, dir.getChildFile ("hover-character-2x.png"), 2.0f);
        hover (*content, { 5.0f, 5.0f });
        // Non-default settings, two stages bypassed.
        setParam (proc, params::eqLow, 3.5f); setParam (proc, params::eqHigh, -2.0f);
        setParam (proc, params::character, 0.75f); setParam (proc, params::limiterDrive, 9.0f);
    });
    pump (proc, feed, 150);   // let any motion settle, so the flip starts at once
    ui ([&]
    {
        setParam (proc, params::eqBypass, 1.0f);
        save (*ed, dir.getChildFile ("flip-mid-2x.png"), 2.0f);   // motion frame 1: the leaf edge-on
    });
    juce::Thread::sleep (60);
    ui ([&]
    {
        save (*ed, dir.getChildFile ("flip-down-2x.png"), 2.0f);  // motion frame 2: face-down
        setParam (proc, params::limiterBypass, 1.0f);
    });
    Feed loud = feed; loud.lim = 0.0f; loud.outDb = 0.6f;   // output over 0 dBFS: the over slip latches
    pump (proc, loud);
    ui ([&]
    {
        save (*ed, dir.getChildFile ("bypassed-over-2x.png"), 2.0f);
        setParam (proc, params::eqBypass, 0.0f); setParam (proc, params::limiterBypass, 0.0f);
    });

    // The limiter switched to Clean by clicking its segment, which then holds keyboard focus.
    // The segment lights only through the parameter, so the capture shows the round trip.
    juce::Button* clean = nullptr;
    ui ([&]
    {
        clean = dynamic_cast<juce::Button*> (findByTitle (*content, "Limiter mode Clean"));
        if (clean == nullptr) return;
        ed->addToDesktop (0); ed->setVisible (true);
        clean->triggerClick();
        clean->grabKeyboardFocus();
    });
    if (clean != nullptr)
    {
        pump (proc, feed, 150);
        ui ([&]
        {
            std::cout << "limiter_mode after clicking Clean: " << proc.apvts.getParameter (params::limiterMode)->getCurrentValueAsText() << "\n";
            save (*ed, dir.getChildFile ("mode-clean-focus-2x.png"), 2.0f);
            ed->removeFromDesktop();
        });
    }

    // Keyboard focus on the Character knob.
    juce::Component* knob = nullptr;
    ui ([&]
    {
        setParam (proc, params::limiterMode, 0.0f);
        knob = findByTitle (*content, "Character amount");
        if (knob == nullptr) return;
        ed->addToDesktop (0); ed->setVisible (true);
        knob->grabKeyboardFocus();
    });
    if (knob != nullptr)
    {
        pump (proc, feed, 60);
        ui ([&]
        {
            save (*ed, dir.getChildFile ("focus-2x.png"), 2.0f);
            ed->removeFromDesktop();
        });
    }

    // Match Loudness on, slot B selected, with the tooltip of the match key showing; then the
    // readouts' tooltip, which has to stay inside the window at its right edge.
    juce::Button* b = nullptr;
    ui ([&]
    {
        juce::Component::unfocusAllComponents();
        hover (*content, { 5.0f, 5.0f });
        b = dynamic_cast<juce::Button*> (findByTitle (*content, "Compare B"));
        if (b == nullptr) return;
        b->triggerClick();
        setParam (proc, params::matchLoudness, 1.0f);
    });
    if (b != nullptr)
    {
        Feed matched = feed; matched.match = -6.7f; matched.lufs = -16.1f; matched.truePeak = 0.9f;   // a true peak is never below the sample peak (+0.6)
        pump (proc, matched, 150);
        ui ([&]
        {
            std::cout << "compare slot " << proc.compareSlot() << ", match " << proc.apvts.getParameter (params::matchLoudness)->getCurrentValueAsText() << "\n";
            showTip (*content, "Match loudness");
            save (*ed, dir.getChildFile ("match-b-tip-2x.png"), 2.0f);
            showTip (*content, "Output loudness and true peak");
            save (*ed, dir.getChildFile ("readouts-tip-2x.png"), 2.0f);
            hideTips (*content);
            setParam (proc, params::matchLoudness, 0.0f);
        });
    }

    // The whole plugin bypassed from the header key, with its tooltip: the key reads BYPASSED,
    // every leaf lies face down and the gain-reduction meters rest.
    juce::Button* all = nullptr;
    ui ([&]
    {
        all = dynamic_cast<juce::Button*> (findByTitle (*content, "Bypass all"));
        if (all != nullptr) setParam (proc, params::bypass, 1.0f);
    });
    if (all != nullptr)
    {
        Feed off = feed; off.gr[0] = off.gr[1] = off.gr[2] = 0.0f; off.lim = 0.0f;   // as the processor reports them while bypassed
        pump (proc, off, 1500);   // the held readings fall away
        ui ([&]
        {
            std::cout << "bypass " << (all->getToggleState() ? "on" : "off") << "\n";
            showTip (*content, "Bypass all");
            save (*ed, dir.getChildFile ("bypass-all-tip-2x.png"), 2.0f);
            hideTips (*content);
            setParam (proc, params::bypass, 0.0f);
        });
        pump (proc, feed, 400);
    }

    // The copy key just clicked ("COPIED"), holding keyboard focus.
    juce::Button* copy = nullptr;
    ui ([&]
    {
        copy = dynamic_cast<juce::Button*> (findByTitle (*content, "Copy to A"));
        if (copy == nullptr) return;
        ed->addToDesktop (0); ed->setVisible (true);
        copy->triggerClick();
        copy->grabKeyboardFocus();
    });
    if (copy != nullptr)
    {
        pump (proc, feed, 100);
        ui ([&]
        {
            save (*ed, dir.getChildFile ("copied-focus-2x.png"), 2.0f);
            ed->removeFromDesktop();
        });
    }

    // The In readouts' tooltip (right of the In board), and the undo key's, which names the
    // last step (the switch to B above, and the copy).
    ui ([&]
    {
        juce::Component::unfocusAllComponents();
        hover (*content, { 5.0f, 5.0f });
    });
    pump (proc, feed, 100);
    ui ([&]
    {
        showTip (*content, "Input loudness");
        save (*ed, dir.getChildFile ("in-readouts-tip-2x.png"), 2.0f);
        showTip (*content, "Undo");
        save (*ed, dir.getChildFile ("undo-tip-2x.png"), 2.0f);
        hideTips (*content);
        ed->setSize (720, 450);   // smallest and largest window sizes
    });
    pump (proc, feed, 60);
    ui ([&]
    {
        save (*ed, dir.getChildFile ("window-75pct-2x.png"), 2.0f);
        showTip (*content, "Character amount"); save (*ed, dir.getChildFile ("window-75pct-tip-2x.png"), 2.0f); hideTips (*content);
        ed->setSize (1920, 1200);
    });
    pump (proc, feed, 60);
    ui ([&]
    {
        save (*ed, dir.getChildFile ("window-200pct.png"), 1.0f);
        ed.reset();
        owner.reset();
    });
}
} // namespace

// An app, so the message loop runs as it does in a host (a plain program has no loop to run on
// macOS). It renders on start and quits when the script is done.
struct Snapshots final : juce::JUCEApplication
{
    const juce::String getApplicationName() override { return "gksnap"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String&) override
    {
        const auto args = getCommandLineParameterArray();
        const juce::File dir (args.isEmpty() ? juce::File::getCurrentWorkingDirectory()
                                             : juce::File::getCurrentWorkingDirectory().getChildFile (args[0]));
        dir.createDirectory();
        steps = std::thread ([dir]
        {
            script (dir);
            std::cout.flush();
            juce::MessageManager::callAsync ([] { quit(); });
        });
    }

    void shutdown() override
    {
        if (steps.joinable()) steps.join();
    }

    std::thread steps;
};

#if JUCE_WINDOWS
// The plugin's JUCE code is built for windowed apps, whose start-up reads the command line
// itself and is called from WinMain; gksnap is a console program, so it calls that from main.
static juce::JUCEApplicationBase* createSnapshots() { return new Snapshots(); }

int main()
{
    juce::JUCEApplicationBase::createInstance = &createSnapshots;
    return juce::JUCEApplicationBase::main();
}
#else
START_JUCE_APPLICATION (Snapshots)
#endif
