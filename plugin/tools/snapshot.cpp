// Renders Good Knob's editor offscreen to PNG, one file per state, so the window can be
// checked without a host or a screen capture. Usage: gksnap <outDir>
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
struct Feed   // representative meter activity, re-fed every few milliseconds like the audio thread would
{
    float inDb = -9.0f, outDb = -1.4f, gr[3] { 2.2f, 3.6f, 1.1f }, lim = 1.8f;
    void apply (GoodKnobProcessor& p) const
    {
        p.meters.inPeak[0] = juce::Decibels::decibelsToGain (inDb);
        p.meters.inPeak[1] = juce::Decibels::decibelsToGain (inDb - 1.7f);
        p.meters.outPeak[0] = juce::Decibels::decibelsToGain (outDb);
        p.meters.outPeak[1] = juce::Decibels::decibelsToGain (outDb - 0.8f);
        p.meters.grLow = gr[0]; p.meters.grMid = gr[1]; p.meters.grHigh = gr[2]; p.meters.grLimiter = lim;
    }
};

void pump (GoodKnobProcessor& p, const Feed& f, int ms = 300)
{
    for (int t = 0; t < ms; t += 5)
    {
        f.apply (p);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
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

void save (juce::Component& c, const juce::File& f, float scale)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
    std::cout << f.getFullPathName() << "  " << img.getWidth() << "x" << img.getHeight() << "\n";
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                   : juce::File::getCurrentWorkingDirectory());
    dir.createDirectory();

    GoodKnobProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto& content = *ed->getChildComponent (0);
    Feed feed;

    // Resting window with signal, at 1x and on a 2x display.
    pump (proc, feed);
    save (*ed, dir.getChildFile ("window-1x.png"), 1.0f);
    save (*ed, dir.getChildFile ("window-2x.png"), 2.0f);

    // Hovering the Character board.
    hover (content, { 470.0f, 300.0f });
    pump (proc, feed, 60);
    save (*ed, dir.getChildFile ("hover-character-2x.png"), 2.0f);
    hover (content, { 5.0f, 5.0f });

    // Non-default settings, two stages bypassed.
    setParam (proc, params::eqLow, 3.5f); setParam (proc, params::eqHigh, -2.0f);
    setParam (proc, params::character, 0.75f); setParam (proc, params::limiterDrive, 9.0f);
    pump (proc, feed, 150);                                    // let any motion settle, so the flip starts at once
    setParam (proc, params::eqBypass, 1.0f);
    save (*ed, dir.getChildFile ("flip-mid-2x.png"), 2.0f);   // motion frame 1: the leaf edge-on
    juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
    save (*ed, dir.getChildFile ("flip-down-2x.png"), 2.0f);  // motion frame 2: face-down
    setParam (proc, params::limiterBypass, 1.0f);
    Feed loud = feed; loud.lim = 0.0f; loud.outDb = 0.6f;   // output over 0 dBFS: the over slip latches
    pump (proc, loud);
    save (*ed, dir.getChildFile ("bypassed-over-2x.png"), 2.0f);
    setParam (proc, params::eqBypass, 0.0f); setParam (proc, params::limiterBypass, 0.0f);

    // The limiter switched to Clean by clicking its segment, which then holds keyboard focus.
    // The segment lights only through the parameter, so the capture shows the round trip.
    if (auto* m = dynamic_cast<juce::Button*> (findByTitle (content, "Limiter mode Clean")))
    {
        ed->addToDesktop (0); ed->setVisible (true);
        m->triggerClick();
        m->grabKeyboardFocus();
        pump (proc, feed, 150);
        std::cout << "limiter_mode after clicking Clean: " << proc.apvts.getParameter (params::limiterMode)->getCurrentValueAsText() << "\n";
        save (*ed, dir.getChildFile ("mode-clean-focus-2x.png"), 2.0f);
        ed->removeFromDesktop();
    }
    setParam (proc, params::limiterMode, 0.0f);

    // Keyboard focus on the Character knob.
    if (auto* k = findByTitle (content, "Character amount"))
    {
        ed->addToDesktop (0); ed->setVisible (true);
        k->grabKeyboardFocus();
        pump (proc, feed, 60);
        save (*ed, dir.getChildFile ("focus-2x.png"), 2.0f);
        ed->removeFromDesktop();
    }

    // The Measured panel.
    if (auto* b = dynamic_cast<juce::Button*> (findByTitle (content, "Measured")))
    {
        b->onClick();
        pump (proc, feed, 60);
        save (*ed, dir.getChildFile ("measured-2x.png"), 2.0f);
        b->onClick();
    }

    // Smallest and largest window sizes.
    ed->setSize (720, 450);  pump (proc, feed, 60); save (*ed, dir.getChildFile ("window-75pct-2x.png"), 2.0f);
    ed->setSize (1920, 1200); pump (proc, feed, 60); save (*ed, dir.getChildFile ("window-200pct.png"), 1.0f);

    ed.reset();
    return 0;
}
