#include "PluginEditor.h"

using namespace neo;

namespace
{
    // NoviChords palette: #A30000 red, #FF7700 orange, #004777 deep blue, #EFD28D sand, #00AFB5 teal
    const juce::Colour red       { 0xffa30000 };
    const juce::Colour orange    { 0xffff7700 };
    const juce::Colour deepBlue  { 0xff004777 };
    const juce::Colour sand      { 0xffefd28d };
    const juce::Colour teal      { 0xff00afb5 };

    const juce::Colour navy      = deepBlue.darker (0.45f);                   // dark base (panels, text on light keys)
    const juce::Colour cyan      = teal;
    const juce::Colour blue      = red;                                       // your key's chords on the circle
    const juce::Colour green     = teal;                                      // "MIDI captured", drag strip
    const juce::Colour yellow    = orange;
    const juce::Colour plum      = navy;
    const juce::Colour indigo    = deepBlue;                                  // raised surfaces, borders, black keys
    const juce::Colour mint      = juce::Colours::white.interpolatedWith (sand, 0.35f);

    const juce::Colour bg        = deepBlue.darker (0.8f);                    // window background
    const juce::Colour panel     = navy;                                      // panels
    const juce::Colour panelEdge = indigo;                                    // borders
    const juce::Colour cream     = mint;                                      // main text
    const juce::Colour muted     = sand.interpolatedWith (navy, 0.4f);        // secondary text
    const juce::Colour gold      = orange;                                    // accent / active
    const juce::Colour rose      = teal;                                      // suggestion badges, colour chords
    const juce::Colour recRed    = red.brighter (0.6f);
    const juce::Colour ivory     = juce::Colours::white.interpolatedWith (sand, 0.5f);                                      // white keys
    const juce::Colour ebony     = indigo;                                    // black keys

    constexpr int W = 1200, H = 780;

    juce::String u (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String noteWithOctave (int n)
    {
        static const char* names[] = { "C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B" };
        return u8 (names[n % 12]) + juce::String (n / 12 - 1);
    }

    // Circle of fifths labels, clockwise from the top
    const char* kMajorNames[12] = { "C", "G", "D", "A", "E", "B", "F♯", "D♭", "A♭", "E♭", "B♭", "F" };
    const char* kMinorNames[12] = { "Am", "Em", "Bm", "F♯m", "C♯m", "G♯m", "E♭m", "B♭m", "Fm", "Cm", "Gm", "Dm" };
    const char* kSigs[12]       = { "", "1♯", "2♯", "3♯", "4♯", "5♯", "6♯/6♭", "5♭", "4♭", "3♭", "2♭", "1♭" };

    bool majorLike (Family f)
    {
        return f == Family::Major || f == Family::Dominant || f == Family::Sus || f == Family::AugMaj;
    }

    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
        g.setColour (muted);
        g.setFont (font (11.0f, true));
        g.drawText (title, r.reduced (16.0f, 12.0f).removeFromTop (14.0f), juce::Justification::centredLeft);
    }
}

//==============================================================================
NoviChordsEditor::Theme::Theme()
{
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::arrowColourId, gold);
    setColour (juce::ComboBox::focusedOutlineColourId, gold);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, gold);
    setColour (juce::PopupMenu::highlightedTextColourId, bg);
    setColour (juce::Slider::backgroundColourId, panel);
    setColour (juce::Slider::trackColourId, gold.withAlpha (0.55f));
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, panelEdge);
    setColour (juce::Label::textColourId, muted);
    setColour (juce::TextButton::buttonColourId, ebony);
    setColour (juce::TextButton::buttonOnColourId, recRed);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::TextButton::textColourOnId, cream);
}

void NoviChordsEditor::Theme::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto pill = r.removeFromLeft (38.0f).withSizeKeepingCentre (34.0f, 18.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? gold : panelEdge);
    g.fillRoundedRectangle (pill, 9.0f);
    g.setColour (on ? bg : (hover ? cream : muted));
    const float x = on ? pill.getRight() - 16.0f : pill.getX() + 2.0f;
    g.fillEllipse (x, pill.getY() + 2.0f, 14.0f, 14.0f);
    g.setColour (cream);
    g.setFont (font (13.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (6.0f), juce::Justification::centredLeft);
}

void NoviChordsEditor::Theme::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool hover, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : base;
    if (! b.isEnabled()) c = c.withAlpha (0.4f);
    else if (down)       c = c.brighter (0.2f);
    else if (hover)      c = c.brighter (0.1f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

//==============================================================================
NoviChordsEditor::NoviChordsEditor (NoviChordsProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&theme);

    auto addLabel = [this] (juce::Component& c, const juce::String& text) {
        auto* l = labels.add (new juce::Label ({}, text.toUpperCase()));
        l->setFont (font (11.0f, true));
        l->attachToComponent (&c, false);
        addAndMakeVisible (l);
    };

    auto setupCombo = [this, addLabel] (juce::ComboBox& box, const char* paramId, const juce::String& label) {
        auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId));
        box.addItemList (param->choices, 1);
        addAndMakeVisible (box);
        comboAttachments.push_back (std::make_unique<ComboAttach> (proc.apvts, paramId, box));
        addLabel (box, label);
    };

    setupCombo (keyBox,        ParamID::key,        "Key");
    setupCombo (scaleBox,      ParamID::scale,      "Scale / mode");
    setupCombo (styleBox,      ParamID::style,      "Style");
    setupCombo (complexityBox, ParamID::complexity, "Complexity");
    setupCombo (voicingBox,    ParamID::voicing,    "Voicing");

    auto setupSlider = [this, addLabel] (juce::Slider& s, const char* paramId, const juce::String& label, const juce::String& suffix) {
        s.setSliderStyle (juce::Slider::LinearBar);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 0, 0);
        s.setTextValueSuffix (suffix);
        s.setColour (juce::Slider::textBoxTextColourId, cream);
        addAndMakeVisible (s);
        sliderAttachments.push_back (std::make_unique<SliderAttach> (proc.apvts, paramId, s));
        addLabel (s, label);
    };

    setupSlider (octaveSlider,   ParamID::octave,   "Octave", "");
    setupSlider (strumSlider,    ParamID::strum,    "Strum",  " ms");
    setupSlider (humanizeSlider, ParamID::humanize, "Humanize", " %");

    addAndMakeVisible (voiceLeadButton);
    voiceLeadAttachment = std::make_unique<ButtonAttach> (proc.apvts, ParamID::voiceLead, voiceLeadButton);
    voiceLeadButton.setTooltip ("Off: every key plays the same voicing each time. On: inversions follow the previous chord.");

    // Recorder
    quantizeBox.addItemList (NoviChordsProcessor::quantizeNames(), 1);
    quantizeBox.setSelectedItemIndex (proc.quantizeIndex, juce::dontSendNotification);
    quantizeBox.onChange = [this] { proc.quantizeIndex = quantizeBox.getSelectedItemIndex(); repaint(); };
    addAndMakeVisible (quantizeBox);

    recButton.setClickingTogglesState (false);
    recButton.onClick   = [this] { recorderMessage.clear(); proc.startRecording(); updateRecorderButtons(); };
    stopButton.onClick  = [this] { proc.stopRecording(); updateRecorderButtons(); };
    clearButton.onClick = [this] { recorderMessage.clear(); proc.clearRecording(); updateRecorderButtons(); };
    saveButton.onClick  = [this] { saveMidiToMusicFolder(); };
    for (auto* b : { &recButton, &stopButton, &clearButton, &saveButton })
        addAndMakeVisible (b);

    take = proc.getTake();
    shownTakeVersion = proc.getTakeVersion();

    setSize (W, H);
    refreshEngine();
    updateRecorderButtons();
    applyPage();
    startTimerHz (30);
}

NoviChordsEditor::~NoviChordsEditor()
{
    stopTimer();
    if (pressedSlot >= 0)
        proc.auditionSlot (pressedSlot, false);
    setLookAndFeel (nullptr);
}

void NoviChordsEditor::refreshEngine()
{
    shownSettings = proc.currentSettings();
    engine.update (shownSettings);
    currentSlot = proc.lastSlot.load();
    if (currentSlot >= 0) memoryName = u (engine.chordName (currentSlot));
    else if (currentSlot == -2) memoryName = mapNowName;
    suggestions = engine.suggest (currentSlot >= 0 ? currentSlot : 0, 5);
}

void NoviChordsEditor::updateRecorderButtons()
{
    const bool rec = proc.isRecording();
    const bool hasTake = ! proc.getTake().empty();
    recButton.setToggleState (rec, juce::dontSendNotification);
    recButton.setButtonText (rec ? u8 ("● Rec") : u8 ("● Rec"));
    stopButton.setEnabled (rec);
    clearButton.setEnabled (rec || hasTake);
    saveButton.setEnabled (! rec && hasTake);
}

void NoviChordsEditor::timerCallback()
{
    const int counter = proc.playCounter.load();
    const int tv = proc.getTakeVersion();
    bool dirty = false;

    if (proc.currentSettings() != shownSettings || counter != shownCounter)
    {
        shownCounter = counter;
        refreshEngine();
        dirty = true;
    }
    if (tv != shownTakeVersion)
    {
        shownTakeVersion = tv;
        take = proc.getTake();
        updateRecorderButtons();
        dirty = true;
    }

    if (proc.seqRow.load() != shownSeqRow || proc.seqStep.load() != shownSeqStep)
    {
        shownSeqRow = proc.seqRow.load();
        shownSeqStep = proc.seqStep.load();
        dirty = true;
    }

    if (flashCell >= 0 && juce::Time::getMillisecondCounter() >= flashUntil)
    {
        flashCell = -1;
        dirty = true;
    }

    if (dirty)
        repaint();
    else if (proc.isRecording())
        repaint (recArea.toNearestInt());   // blink the record light
}

//==============================================================================
void NoviChordsEditor::resized()
{
    const int top = 88, h = 30;
    int x = 24;
    auto place = [&] (juce::Component& c, int w) { c.setBounds (x, top, w, h); x += w + 12; };
    place (keyBox, 76);
    place (scaleBox, 176);
    place (styleBox, 120);
    place (complexityBox, 122);
    place (voicingBox, 150);
    place (octaveSlider, 60);
    place (strumSlider, 70);
    place (humanizeSlider, 70);

    voiceLeadButton.setBounds (W - 24 - 190, 20, 190, 26);
    pageTabs[0] = { 600.0f, 18.0f, 70.0f, 26.0f };
    pageTabs[1] = { 676.0f, 18.0f, 110.0f, 26.0f };

    const float rightX = (float) W - 24.0f - 300.0f;
    keyboardArea = { 24.0f, 136.0f, rightX - 16.0f - 24.0f, 220.0f };

    const float py = 372.0f, ph = (float) H - py - 20.0f;
    nowArea   = { 24.0f, py, 200.0f, ph };
    nextArea  = { 236.0f, py, 296.0f, ph };
    styleArea = { 544.0f, py, keyboardArea.getRight() - 544.0f, ph };

    circleArea = { rightX, 128.0f, 300.0f, 342.0f };
    recArea    = { rightX, 482.0f, 300.0f, (float) H - 482.0f - 20.0f };

    // harmony map: view tabs in the title row, content between title and hint line
    {
        const float tw = 46.0f, gap = 4.0f;
        float tx = circleArea.getRight() - 14.0f - 3.0f * tw - 2.0f * gap;
        for (auto& t : viewTabs) { t = { tx, circleArea.getY() + 9.0f, tw, 19.0f }; tx += tw + gap; }
        mapContent = circleArea.withTrimmedTop (36.0f).withTrimmedBottom (28.0f).reduced (10.0f, 0.0f);
    }

    // circle geometry
    const float d = juce::jmin (circleArea.getWidth() - 48.0f, circleArea.getHeight() - 70.0f);
    circleCentre = { circleArea.getCentreX(), circleArea.getY() + 44.0f + d * 0.5f };
    rOuter = d * 0.5f;
    rMid = rOuter * 0.69f;
    rInner = rOuter * 0.40f;

    // recorder layout
    auto r = recArea.reduced (14.0f, 12.0f).withTrimmedTop (22.0f);
    auto row = r.removeFromTop (28.0f).toNearestInt();
    recButton.setBounds (row.removeFromLeft (60));   row.removeFromLeft (6);
    stopButton.setBounds (row.removeFromLeft (50));  row.removeFromLeft (6);
    clearButton.setBounds (row.removeFromLeft (50)); row.removeFromLeft (8);
    quantizeBox.setBounds (row);
    r.removeFromTop (24.0f);                          // status line
    rollArea = r.removeFromTop (78.0f);
    r.removeFromTop (8.0f);
    dragStrip = r.removeFromTop (48.0f);
    r.removeFromTop (8.0f);
    saveButton.setBounds (r.removeFromTop (24.0f).removeFromRight (96.0f).toNearestInt());

    // Key rectangles: white first (C D E F G A B), then black on top.
    const float kw = keyboardArea.getWidth() / 7.0f;
    const int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int i = 0; i < 7; ++i)
        keyRects[(size_t) whites[i]] = { keyboardArea.getX() + kw * i, keyboardArea.getY(), kw, keyboardArea.getHeight() };

    const int blacks[5] = { 1, 3, 6, 8, 10 };
    const int afterWhite[5] = { 0, 1, 3, 4, 5 };
    const float bw = kw * 0.68f, bh = keyboardArea.getHeight() * 0.56f;
    for (int i = 0; i < 5; ++i)
    {
        const float cx = keyboardArea.getX() + kw * (afterWhite[i] + 1);
        keyRects[(size_t) blacks[i]] = { cx - bw * 0.5f, keyboardArea.getY(), bw, bh };
    }

    if (proc.editorPage == 1)
    {
        // Chord Map page: a compact control row, then the map
        int mx = 24;
        auto put = [&] (juce::Component& c, int w) { c.setBounds (mx, top, w, h); mx += w + 12; };
        put (voicingBox, 150);
        put (octaveSlider, 60);
        put (strumSlider, 70);
        put (humanizeSlider, 70);
        mx += 8;
        recButton.setBounds (mx, top, 62, h);   mx += 68;
        stopButton.setBounds (mx, top, 52, h);  mx += 58;
        clearButton.setBounds (mx, top, 52, h);
        dragStrip = { (float) W - 24.0f - 230.0f, (float) top - 4.0f, 230.0f, 38.0f };
        layoutMap();
    }
}

void NoviChordsEditor::applyPage()
{
    const bool map = proc.editorPage == 1;
    for (auto* c : std::initializer_list<juce::Component*> { &keyBox, &scaleBox, &styleBox, &complexityBox, &quantizeBox, &saveButton })
        c->setVisible (! map);
    pressedCell = -1;
    resized();
    repaint();
}

//==============================================================================
int NoviChordsEditor::hitTestSlot (juce::Point<float> p) const
{
    for (int s : { 1, 3, 6, 8, 10 })
        if (keyRects[(size_t) s].contains (p)) return s;
    for (int s : { 0, 2, 4, 5, 7, 9, 11 })
        if (keyRects[(size_t) s].contains (p)) return s;
    for (auto& [r, slot] : suggestionRects)
        if (r.contains (p)) return slot;
    return -1;
}

std::pair<int, int> NoviChordsEditor::hitTestCircle (juce::Point<float> p) const
{
    if (proc.mapView != 0)
        return { -1, -1 };
    const auto d = p - circleCentre;
    const float r = std::hypot (d.x, d.y);
    int ring = -1;
    if (r >= rMid && r <= rOuter) ring = 0;
    else if (r >= rInner && r < rMid) ring = 1;
    if (ring < 0) return { -1, -1 };

    float a = std::atan2 (d.x, -d.y);   // clockwise from 12 o'clock
    if (a < 0) a += juce::MathConstants<float>::twoPi;
    const int idx = (int) std::floor ((a + juce::MathConstants<float>::pi / 12.0f) / (juce::MathConstants<float>::pi / 6.0f)) % 12;
    return { ring, idx };
}

juce::Point<float> NoviChordsEditor::circlePoint (int ring, int index, float radialOffset) const
{
    const float r = (ring == 0 ? (rMid + rOuter) * 0.5f : (rInner + rMid) * 0.5f) + radialOffset;
    const float a = (float) index * juce::MathConstants<float>::pi / 6.0f;
    return { circleCentre.x + r * std::sin (a), circleCentre.y - r * std::cos (a) };
}

std::pair<int, int> NoviChordsEditor::circlePosFor (int pc, Family f) const
{
    pc = ((pc % 12) + 12) % 12;
    if (majorLike (f))
        return { 0, (pc * 7) % 12 };
    return { 1, (((pc - 9 + 12) % 12) * 7) % 12 };
}

int NoviChordsEditor::hitTestMap (juce::Point<float> p) const
{
    if (proc.mapView == 0 || ! mapContent.contains (p))
        return -1;
    for (auto it = mapHits.rbegin(); it != mapHits.rend(); ++it)
        if (it->first.contains (p))
            return it->second;
    return -1;
}

void NoviChordsEditor::mouseMove (const juce::MouseEvent& e)
{
    const int hm = hitTestMap (e.position);
    bool overTab = false;
    for (auto& t : viewTabs) overTab |= t.contains (e.position);
    for (auto& sh : sigHits) overTab |= sh.r.contains (e.position);
    if (hm != hoverMapSlot)
    {
        hoverMapSlot = hm;
        repaint (circleArea.toNearestInt());
    }
    const auto h = hitTestCircle (e.position);
    if (h != hoverCircle)
    {
        hoverCircle = h;
        repaint (circleArea.toNearestInt());
    }
    const bool overStrip = dragStrip.contains (e.position) && ! take.empty() && ! proc.isRecording();
    setMouseCursor (overStrip ? juce::MouseCursor::DraggingHandCursor
                              : (h.first >= 0 || hm >= 0 || overTab || hitTestSlot (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor
                                                                                : juce::MouseCursor::NormalCursor));
}

void NoviChordsEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (proc.sigSource > 0 && recipeListArea.contains (e.position))
    {
        auto& sc = recipeScroll[(size_t) proc.sigSource];
        sc = juce::jlimit (0.0f, recipeScrollMax, sc - w.deltaY * 160.0f);
        repaint (styleArea.toNearestInt());
    }
}

void NoviChordsEditor::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (pageTabs[(size_t) i].contains (e.position))
        {
            proc.editorPage = i;
            applyPage();
            return;
        }

    dragStarted = false;
    dragFromStrip = dragStrip.contains (e.position) && ! take.empty() && ! proc.isRecording();
    if (dragFromStrip)
        return;

    if (proc.editorPage == 1)
    {
        mapMouseDown (e.position);
        return;
    }

    for (int i = 0; i < 3; ++i)
        if (viewTabs[(size_t) i].contains (e.position))
        {
            proc.mapView = i;
            hoverCircle = { -1, -1 };
            hoverMapSlot = -1;
            repaint (circleArea.toNearestInt());
            return;
        }

    for (const auto& sh : sigHits)
    {
        if (! sh.r.contains (e.position))
            continue;
        if ((sh.type == 5 || sh.type == 6 || sh.type == 8) && ! recipeListArea.contains (e.position))
            continue;   // part of a row scrolled out of view
        if (sh.type == 0)
        {
            if (proc.seqRow.load() == sh.index)
                proc.stopProgression();
            else
            {
                proc.clearRecipe();          // style moves use the key's own chords
                engine.update (proc.currentSettings());
                static const double beats[] = { 2.0, 4.0, 8.0 };
                const auto& progs = engine.styleSet().progressions;
                if (sh.index < (int) progs.size())
                    proc.playProgression (sh.index, progs[(size_t) sh.index].keys, beats[juce::jlimit (0, 2, proc.sigLengthIndex)], proc.sigLoop);
            }
        }
        else if (sh.type == 1)
        {
            pressedSlot = sh.index;
            proc.auditionSlot (sh.index, true);
        }
        else if (sh.type == 2) proc.sigLengthIndex = sh.index;
        else if (sh.type == 3) proc.sigLoop = ! proc.sigLoop;
        else if (sh.type == 4) proc.sigSource = sh.index;
        else if (sh.type == 5)
        {
            if (proc.seqRow.load() == 100 + sh.index)
                proc.stopProgression();
            else
            {
                proc.loadRecipe (sh.index);
                const auto& rc = recipes()[(size_t) sh.index];
                const auto steps = recipeLayout (sh.index, -1).stepsA;
                proc.playSteps (100 + sh.index, steps, std::vector<double> (steps.size(), rc.beats), proc.sigLoop);
            }
        }
        else if (sh.type == 6)
        {
            proc.recipeToMidi (sh.index);
            recorderMessage = juce::String::fromUTF8 ("⇩ ") + juce::String::fromUTF8 (recipes()[(size_t) sh.index].name.c_str()) + " is in the recorder";
        }
        else if (sh.type == 7)
        {
            if (proc.seqRow.load() >= 100) proc.stopProgression();
            proc.clearRecipe();
        }
        else if (sh.type == 8)
        {
            proc.loadRecipe (sh.index / 64);
            pressedSlot = sh.index % 64;
            proc.auditionSlot (pressedSlot, true);
        }
        else if (sh.type == 9)
        {
            const auto fam = proc.sigSource == 2 ? RecipeFamily::Sade : RecipeFamily::Neptunes;
            const auto desc = proc.writeSection (fam);
            recorderMessage = desc.isNotEmpty() ? juce::String::fromUTF8 ("✦ Section written — drag it in") : juce::String();
        }
        refreshEngine();
        repaint();
        return;
    }

    if (const int mapSlot = hitTestMap (e.position); mapSlot >= 0)
    {
        pressedSlot = mapSlot;
        proc.auditionSlot (mapSlot, true);
        return;
    }

    const auto [ring, idx] = hitTestCircle (e.position);
    if (ring >= 0)
    {
        const bool minorNow = scaleIsMinor (shownSettings.scale);
        if (ring == 0)
        {
            const int pc = (idx * 7) % 12;
            proc.setKeyAndScale (pc, minorNow ? Scale::Ionian : shownSettings.scale);
        }
        else
        {
            const int pc = (idx * 7 + 9) % 12;
            proc.setKeyAndScale (pc, minorNow ? shownSettings.scale : Scale::Aeolian);
        }
        return;
    }

    const int slot = hitTestSlot (e.position);
    if (slot >= 0)
    {
        pressedSlot = slot;
        proc.auditionSlot (slot, true);
    }
}

void NoviChordsEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragFromStrip || dragStarted || e.getDistanceFromDragStart() < 4)
        return;

    dragStarted = true;
    const auto file = proc.writeTakeToTempMidi (proc.quantizeIndex);
    if (file.existsAsFile())
    {
        recorderMessage = "Dropped: " + file.getFileName();
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
    else
    {
        recorderMessage = "Could not write the MIDI file";
    }
    repaint (recArea.toNearestInt());
}

void NoviChordsEditor::mouseUp (const juce::MouseEvent&)
{
    if (pressedCell >= 0)
    {
        const auto& c = mapCells[(size_t) pressedCell];
        if (c.kind == 1) proc.playNotes (1, {}, {}, false);
        if (c.kind == 2) proc.playNotes (2, {}, {}, false);
        pressedCell = -1;
        repaint();
    }
    if (pressedSlot >= 0)
    {
        proc.auditionSlot (pressedSlot, false);
        pressedSlot = -1;
    }
    dragFromStrip = false;
}

void NoviChordsEditor::saveMidiToMusicFolder()
{
    auto temp = proc.writeTakeToTempMidi (proc.quantizeIndex);
    if (! temp.existsAsFile())
        return;
    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("NoviChords");
    dir.createDirectory();
    auto dest = dir.getNonexistentChildFile (temp.getFileNameWithoutExtension(), ".mid", false);
    if (temp.copyFileTo (dest))
    {
        recorderMessage = "Saved to Music/NoviChords";
        dest.revealToUser();
    }
    repaint (recArea.toNearestInt());
}

//==============================================================================
void NoviChordsEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    g.setColour (cream);
    g.setFont (font (26.0f, true));
    g.drawText ("NoviChords", 24, 14, 200, 32, juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (font (13.0f));
    g.drawText (u8 ("gospel · soul · neo-soul chord engine"), 170, 20, 400, 24, juce::Justification::centredLeft);
    g.setColour (panelEdge);
    g.fillRect (24.0f, 58.0f, (float) W - 48.0f, 1.0f);

    static const char* pages[] = { "Main", "Chord Map" };
    for (int i = 0; i < 2; ++i)
    {
        const bool on = proc.editorPage == i;
        g.setColour (on ? gold : panelEdge.withAlpha (0.7f));
        g.fillRoundedRectangle (pageTabs[(size_t) i], 13.0f);
        g.setColour (on ? bg : cream);
        g.setFont (font (13.0f, on));
        g.drawText (pages[i], pageTabs[(size_t) i], juce::Justification::centred);
    }

    if (proc.editorPage == 1)
    {
        paintMapPage (g);
        return;
    }

    paintKeyboard (g);
    paintNowPlaying (g, nowArea);
    paintSuggestions (g, nextArea);
    paintStyle (g, styleArea);
    paintMapPanel (g, circleArea);
    paintRecorder (g, recArea);
}

void NoviChordsEditor::paintKeyboard (juce::Graphics& g)
{
    std::array<int, 12> rank {};
    for (size_t i = 0; i < suggestions.size(); ++i)
        rank[(size_t) suggestions[i].slot] = (int) i + 1;

    auto drawBadge = [&] (juce::Rectangle<float> keyR, int r) {
        if (r == 0) return;
        auto b = juce::Rectangle<float> (keyR.getRight() - 24.0f, keyR.getY() + 6.0f, 18.0f, 18.0f);
        g.setColour (rose);
        g.fillEllipse (b);
        g.setColour (bg);
        g.setFont (font (11.0f, true));
        g.drawText (juce::String (r), b, juce::Justification::centred);
    };

    auto drawLabels = [&] (int slot, juce::Rectangle<float> area, bool active, bool dark) {
        const auto textCol = active ? bg : (dark ? cream : ebony);
        g.setColour (active ? navy : (dark ? gold : navy));
        g.setFont (font (dark ? 12.0f : 14.0f, true));
        g.drawText (u (engine.roman (slot)), area.removeFromTop (dark ? 16.0f : 20.0f), juce::Justification::centred);
        g.setColour (textCol);
        g.setFont (font (dark ? 13.0f : 16.0f, true));
        g.drawFittedText (u (engine.chordName (slot)), area.removeFromTop (dark ? 34.0f : 24.0f).toNearestInt(),
                          juce::Justification::centred, 2, 0.8f);
        g.setColour (active ? bg.withAlpha (0.7f) : (dark ? muted : navy.withAlpha (0.6f)));
        g.setFont (font (11.0f));
        g.drawText ("key " + u (ChordEngine::keyLabel (slot)), area.removeFromTop (16.0f), juce::Justification::centred);
    };

    for (int s : { 0, 2, 4, 5, 7, 9, 11 })
    {
        auto r = keyRects[(size_t) s].reduced (2.0f, 0.0f);
        const bool active = s == currentSlot;
        g.setColour (active ? gold : ivory);
        g.fillRoundedRectangle (r, 6.0f);
        if (active)
        {
            g.setColour (gold.withAlpha (0.35f));
            g.drawRoundedRectangle (r.expanded (2.0f), 8.0f, 3.0f);
        }
        drawLabels (s, r.withTop (r.getBottom() - 74.0f).reduced (4.0f, 0.0f), active, false);
        drawBadge (r.withTop (r.getY() + keyboardArea.getHeight() * 0.56f), rank[(size_t) s]);
    }

    for (int s : { 1, 3, 6, 8, 10 })
    {
        auto r = keyRects[(size_t) s];
        const bool active = s == currentSlot;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 3.0f), 6.0f);
        g.setColour (active ? gold : ebony);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (active ? gold.brighter (0.3f) : panelEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        drawLabels (s, r.reduced (4.0f, 0.0f).withTop (r.getBottom() - 72.0f), active, true);
        drawBadge (r, rank[(size_t) s]);
    }
}

void NoviChordsEditor::paintNowPlaying (juce::Graphics& g, juce::Rectangle<float> r)
{
    drawPanel (g, r, "NOW PLAYING");
    auto a = r.reduced (16.0f, 12.0f).withTrimmedTop (22.0f);

    if (currentSlot == -2)
    {
        g.setColour (cream);
        g.setFont (font (32.0f, true));
        g.drawFittedText (mapNowName, a.removeFromTop (42.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.5f);
        g.setColour (gold);
        g.setFont (font (15.0f, true));
        g.drawText ("from the Chord Map", a.removeFromTop (24.0f), juce::Justification::centredLeft);
        return;
    }
    if (currentSlot < 0)
    {
        g.setColour (cream);
        g.setFont (font (14.0f));
        g.drawFittedText (u8 ("Play a key on your controller, or click the keys above.\n\nWhite keys = the 7 chords of your key and mode.\nBlack keys = the style's colour chords."),
                          a.toNearestInt(), juce::Justification::topLeft, 10);
        return;
    }

    g.setColour (cream);
    g.setFont (font (32.0f, true));
    g.drawFittedText (u (engine.chordName (currentSlot)), a.removeFromTop (42.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.5f);
    g.setColour (gold);
    g.setFont (font (17.0f, true));
    g.drawText (u (engine.roman (currentSlot)) + u8 ("  · key ") + u (ChordEngine::keyLabel (currentSlot)),
                a.removeFromTop (26.0f), juce::Justification::centredLeft);

    a.removeFromTop (12.0f);
    g.setColour (muted);
    g.setFont (font (11.0f, true));
    g.drawText ("NOTES SENT", a.removeFromTop (16.0f), juce::Justification::centredLeft);

    juce::StringArray notes;
    std::vector<int> noteNums;
    const int n = proc.lastNoteCount.load();
    for (int i = 0; i < n; ++i)
    {
        noteNums.push_back (proc.lastNotes[(size_t) i].load());
        notes.add (noteWithOctave (noteNums.back()));
    }
    g.setColour (cream);
    g.setFont (font (13.0f));
    g.drawFittedText (notes.joinIntoString ("  "), a.removeFromTop (36.0f).toNearestInt(), juce::Justification::topLeft, 2);
    a.removeFromTop (4.0f);
    drawMiniKeys (g, a.removeFromTop (54.0f), noteNums);

    g.setColour (muted);
    g.setFont (font (12.0f));
    g.drawFittedText (u8 (scaleName (shownSettings.scale)) + "\n" + complexityName (shownSettings.complexity)
                      + "\n" + u8 (voicingName (shownSettings.voicing)),
                      a.toNearestInt(), juce::Justification::bottomLeft, 3);
}

void NoviChordsEditor::paintSuggestions (juce::Graphics& g, juce::Rectangle<float> r)
{
    const juce::String from = currentSlot >= 0 ? u (engine.chordName (currentSlot)) : u (engine.chordName (0));
    drawPanel (g, r, u8 ("TRY NEXT  →  after ") + from);
    auto a = r.reduced (12.0f, 12.0f).withTrimmedTop (24.0f);

    suggestionRects.clear();
    const float rowH = juce::jmin (48.0f, a.getHeight() / 5.0f);

    for (size_t i = 0; i < suggestions.size(); ++i)
    {
        const auto& sg = suggestions[i];
        auto row = a.removeFromTop (rowH).reduced (0.0f, 2.0f);
        suggestionRects.push_back ({ row, sg.slot });

        const bool pressed = sg.slot == pressedSlot;
        g.setColour (pressed ? gold.withAlpha (0.25f) : juce::Colours::white.withAlpha (i % 2 ? 0.0f : 0.025f));
        g.fillRoundedRectangle (row, 6.0f);

        auto badge = row.removeFromLeft (30.0f).withSizeKeepingCentre (20.0f, 20.0f);
        g.setColour (rose);
        g.fillEllipse (badge);
        g.setColour (bg);
        g.setFont (font (11.0f, true));
        g.drawText (juce::String ((int) i + 1), badge, juce::Justification::centred);

        auto keyTag = row.removeFromRight (60.0f);
        g.setColour (gold);
        g.setFont (font (12.0f, true));
        g.drawText ("key " + u (ChordEngine::keyLabel (sg.slot)), keyTag, juce::Justification::centredRight);

        auto top = row.removeFromTop (row.getHeight() * 0.52f);
        g.setColour (cream);
        g.setFont (font (15.0f, true));
        g.drawText (u (engine.chordName (sg.slot)), top.withTrimmedLeft (6.0f), juce::Justification::bottomLeft);
        g.setColour (gold.withAlpha (0.85f));
        g.setFont (font (12.0f, true));
        g.drawText (u (engine.roman (sg.slot)), top.withTrimmedLeft (150.0f), juce::Justification::bottomLeft);

        g.setColour (muted);
        g.setFont (font (11.5f));
        g.drawText (u (sg.reason), row.withTrimmedLeft (6.0f), juce::Justification::topLeft, true);
    }
}

void NoviChordsEditor::drawMiniKeys (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<int>& notes)
{
    if (notes.empty()) return;
    const int lo = (*std::min_element (notes.begin(), notes.end()) / 12) * 12;
    int hi = (*std::max_element (notes.begin(), notes.end()) / 12) * 12 + 11;
    hi = juce::jmax (hi, lo + 23);
    auto isBlack = [] (int n) { const int pc = n % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; };
    auto on = [&] (int n) { return std::find (notes.begin(), notes.end(), n) != notes.end(); };

    int whites = 0;
    for (int n = lo; n <= hi; ++n) whites += isBlack (n) ? 0 : 1;
    const float kw = r.getWidth() / (float) whites;

    std::vector<std::pair<int, float>> blacks;
    float x = r.getX();
    for (int n = lo; n <= hi; ++n)
    {
        if (isBlack (n)) { blacks.push_back ({ n, x }); continue; }
        auto k = juce::Rectangle<float> (x, r.getY(), kw, r.getHeight()).reduced (0.5f, 0.0f);
        g.setColour (on (n) ? gold : ivory);
        g.fillRoundedRectangle (k, 2.0f);
        if (n % 12 == 0)
        {
            g.setColour (navy.withAlpha (0.55f));
            g.setFont (font (7.5f));
            g.drawText ("C" + juce::String (n / 12 - 1), k.withTop (k.getBottom() - 10.0f), juce::Justification::centred);
        }
        x += kw;
    }
    for (auto [n, bx] : blacks)
    {
        auto k = juce::Rectangle<float> (bx - kw * 0.32f, r.getY(), kw * 0.64f, r.getHeight() * 0.6f);
        g.setColour (on (n) ? gold : navy);
        g.fillRoundedRectangle (k, 1.5f);
    }
}

void NoviChordsEditor::paintRecipes (juce::Graphics& g, juce::Rectangle<float> a, RecipeFamily family)
{
    const auto& list = recipes();
    const int ra = proc.activeRecipeA.load(), rb = proc.activeRecipeB.load();
    const int playingRow = proc.seqRow.load(), playingStep = proc.seqStep.load();
    static const char* keyNames[] = { "C", "D♭", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B" };

    // ✦ Write a section + loop
    {
        auto row = a.removeFromTop (30.0f);
        auto btn = row.removeFromLeft (168.0f);
        g.setColour (gold);
        g.fillRoundedRectangle (btn, 8.0f);
        g.setColour (bg);
        g.setFont (font (13.0f, true));
        g.drawText (juce::String::fromUTF8 ("✦  Write me a section"), btn, juce::Justification::centred);
        sigHits.push_back ({ btn, 9, 0 });

        auto loop = row.removeFromRight (60.0f).reduced (2.0f, 5.0f);
        g.setColour (proc.sigLoop ? rose : panelEdge.withAlpha (0.6f));
        g.fillRoundedRectangle (loop, 9.0f);
        g.setColour (proc.sigLoop ? bg : cream);
        g.setFont (font (10.5f, proc.sigLoop));
        g.drawText (juce::String::fromUTF8 ("⟳ Loop"), loop, juce::Justification::centred);
        sigHits.push_back ({ loop, 3, 0 });
    }
    a.removeFromTop (5.0f);

    // status line: what's on the keys
    {
        auto row = a.removeFromTop (30.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (row, 6.0f);
        auto inner = row.reduced (8.0f, 2.0f);
        if (ra >= 0)
        {
            auto clear = inner.removeFromRight (52.0f).withSizeKeepingCentre (52.0f, 18.0f);
            g.setColour (panelEdge.withAlpha (0.8f));
            g.fillRoundedRectangle (clear, 9.0f);
            g.setColour (cream);
            g.setFont (font (10.0f));
            g.drawText (juce::String::fromUTF8 ("✕ Clear"), clear, juce::Justification::centred);
            sigHits.push_back ({ clear, 7, 0 });

            const bool section = rb >= 0 && proc.lastSection.isNotEmpty();
            g.setColour (muted);
            g.setFont (font (9.5f, true));
            g.drawText (section ? "SECTION ON YOUR KEYS + IN THE RECORDER" : "ON YOUR KEYS (from C)", inner.removeFromTop (12.0f), juce::Justification::centredLeft);
            g.setColour (cream);
            g.setFont (font (11.5f, true));
            g.drawFittedText (section ? proc.lastSection : juce::String::fromUTF8 (list[(size_t) ra].name.c_str()),
                              inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        else
        {
            g.setColour (muted);
            g.setFont (font (10.5f));
            g.drawFittedText (juce::String::fromUTF8 ("▶ plays a recipe on your keys  ·  ⇩ MIDI puts it in the recorder  ·  ✦ writes verse → bridge → verse"),
                              inner.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
        }
    }
    a.removeFromTop (6.0f);

    // scrolling list of recipes
    recipeListArea = a;
    std::vector<int> ids;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].family == family) ids.push_back (i);

    const float rowH = 74.0f;
    recipeScrollMax = juce::jmax (0.0f, rowH * (float) ids.size() - a.getHeight());
    auto& scroll = recipeScroll[(size_t) proc.sigSource];
    scroll = juce::jlimit (0.0f, recipeScrollMax, scroll);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (a.toNearestInt());

    ChordEngine re;
    for (size_t k = 0; k < ids.size(); ++k)
    {
        const int id = ids[k];
        const auto& rc = list[(size_t) id];
        auto row = juce::Rectangle<float> (a.getX(), a.getY() + rowH * (float) k - scroll, a.getWidth() - 8.0f, rowH - 4.0f);
        if (row.getBottom() < a.getY() || row.getY() > a.getBottom())
            continue;

        const bool playing = playingRow == 100 + id;
        const bool loaded = ra == id;
        g.setColour (playing ? gold.withAlpha (0.12f) : juce::Colours::white.withAlpha (loaded ? 0.06f : 0.025f));
        g.fillRoundedRectangle (row, 7.0f);
        if (loaded)
        {
            g.setColour (gold.withAlpha (0.5f));
            g.drawRoundedRectangle (row.reduced (0.5f), 7.0f, 1.0f);
        }
        auto in = row.reduced (6.0f, 4.0f);

        // header: play, name, MIDI
        auto head = in.removeFromTop (20.0f);
        auto btn = head.removeFromLeft (20.0f);
        g.setColour (playing ? gold : rose);
        g.fillEllipse (btn);
        g.setColour (bg);
        if (playing) g.fillRect (btn.withSizeKeepingCentre (7.0f, 7.0f));
        else
        {
            juce::Path tri;
            const auto c = btn.getCentre();
            tri.addTriangle (c.x - 3.0f, c.y - 5.0f, c.x - 3.0f, c.y + 5.0f, c.x + 5.5f, c.y);
            g.fillPath (tri);
        }
        sigHits.push_back ({ btn.expanded (3.0f), 5, id });

        auto midi = head.removeFromRight (54.0f).withSizeKeepingCentre (54.0f, 18.0f);
        g.setColour (green.withAlpha (0.22f));
        g.fillRoundedRectangle (midi, 9.0f);
        g.setColour (green);
        g.drawRoundedRectangle (midi.reduced (0.5f), 9.0f, 1.0f);
        g.setFont (font (10.0f, true));
        g.drawText (juce::String::fromUTF8 ("⇩ MIDI"), midi, juce::Justification::centred);
        sigHits.push_back ({ midi, 6, id });

        g.setColour (cream);
        g.setFont (font (12.5f, true));
        g.drawText (juce::String::fromUTF8 (rc.name.c_str()), head.withTrimmedLeft (7.0f), juce::Justification::centredLeft, true);
        sigHits.push_back ({ head, 5, id });

        g.setColour (muted);
        g.setFont (font (9.5f));
        g.drawText (juce::String::fromUTF8 (rc.sub.c_str()) + juce::String::fromUTF8 ("  ·  orig. ") + juce::String::fromUTF8 (keyNames[rc.origKey])
                    + juce::String::fromUTF8 (" · ~") + juce::String (rc.bpm) + " BPM",
                    in.removeFromTop (14.0f), juce::Justification::centredLeft, true);
        in.removeFromTop (2.0f);

        // chord chips in the current key
        auto st = shownSettings;
        st.recipeA = id; st.recipeB = -1;
        re.update (st);
        const auto steps = recipeLayout (id, -1).stepsA;
        const int n = (int) steps.size();
        const float gap = 3.0f;
        const float cw = (in.getWidth() - gap * (float) (n - 1)) / (float) juce::jmax (1, n);
        for (int ci = 0; ci < n; ++ci)
        {
            const int slot = steps[(size_t) ci];
            auto chip = juce::Rectangle<float> (in.getX() + (float) ci * (cw + gap), in.getY(), cw, in.getHeight());
            const bool lit = playing && playingStep == ci;
            g.setColour (lit ? gold : blue);
            g.fillRoundedRectangle (chip, 5.0f);
            g.setColour (lit ? bg : cream);
            g.setFont (font (n > 5 ? 9.5f : 11.0f, true));
            g.drawFittedText (u (re.chordName (slot)), chip.reduced (2.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1, 0.5f);
            sigHits.push_back ({ chip, 8, id * 64 + slot });
        }
    }

    // scroll bar
    if (recipeScrollMax > 0.0f)
    {
        const float frac = a.getHeight() / (a.getHeight() + recipeScrollMax);
        const float h = juce::jmax (24.0f, a.getHeight() * frac);
        const float y = a.getY() + (a.getHeight() - h) * (scroll / recipeScrollMax);
        g.setColour (muted.withAlpha (0.5f));
        g.fillRoundedRectangle (a.getRight() - 4.0f, y, 3.0f, h, 1.5f);
    }
}

void NoviChordsEditor::paintStyle (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& si = styleInfo (shownSettings.style);
    const auto& set = engine.styleSet();
    drawPanel (g, r, proc.sigSource == 0 ? juce::String ("SIGNATURE MOVES")
                                         : (proc.sigSource == 1 ? juce::String ("PRODUCER RECIPES") : juce::String ("PRODUCER RECIPES")));
    sigHits.clear();
    {
        static const char* tabNames[] = { "Style", "Neptunes", "Sade" };
        const float widths[] = { 46.0f, 70.0f, 46.0f };
        float tx = r.getRight() - 14.0f - (widths[0] + widths[1] + widths[2] + 8.0f);
        for (int i = 0; i < 3; ++i)
        {
            auto t = juce::Rectangle<float> (tx, r.getY() + 9.0f, widths[i], 19.0f);
            const bool on = proc.sigSource == i;
            g.setColour (on ? gold : panelEdge.withAlpha (0.6f));
            g.fillRoundedRectangle (t, 9.5f);
            g.setColour (on ? bg : cream);
            g.setFont (font (11.0f, on));
            g.drawText (tabNames[i], t, juce::Justification::centred);
            sigHits.push_back ({ t, 4, i });
            tx += widths[i] + 4.0f;
        }
    }
    auto a = r.reduced (14.0f, 12.0f).withTrimmedTop (24.0f);
    if (proc.sigSource != 0)
    {
        paintRecipes (g, a, proc.sigSource == 2 ? RecipeFamily::Sade : RecipeFamily::Neptunes);
        return;
    }
    g.setColour (gold);
    g.setFont (font (10.5f, true));
    g.drawText (u (si.name).toUpperCase() + (engine.minorMode() ? u8 (" · MINOR KEY") : u8 (" · MAJOR KEY")),
                a.removeFromTop (14.0f), juce::Justification::centredLeft);

    g.setColour (cream.withAlpha (0.8f));
    g.setFont (font (11.0f));
    g.drawFittedText (u (si.blurb), a.removeFromTop (28.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.8f);
    a.removeFromTop (4.0f);

    // playback controls: chord length + loop
    {
        auto row = a.removeFromTop (22.0f);
        g.setColour (muted);
        g.setFont (font (10.0f, true));
        g.drawText ("EACH CHORD", row.removeFromLeft (70.0f), juce::Justification::centredLeft);
        static const char* lens[] = { u8"½ bar", "1 bar", "2 bars" };
        for (int i = 0; i < 3; ++i)
        {
            auto pill = row.removeFromLeft (50.0f).reduced (2.0f, 1.0f);
            const bool sel = proc.sigLengthIndex == i;
            g.setColour (sel ? gold : panelEdge.withAlpha (0.6f));
            g.fillRoundedRectangle (pill, 9.0f);
            g.setColour (sel ? bg : cream);
            g.setFont (font (10.5f, sel));
            g.drawText (juce::String::fromUTF8 (lens[i]), pill, juce::Justification::centred);
            sigHits.push_back ({ pill, 2, i });
        }
        auto loop = row.removeFromRight (56.0f).reduced (2.0f, 1.0f);
        g.setColour (proc.sigLoop ? rose : panelEdge.withAlpha (0.6f));
        g.fillRoundedRectangle (loop, 9.0f);
        g.setColour (proc.sigLoop ? bg : cream);
        g.setFont (font (10.5f, proc.sigLoop));
        g.drawText (u8 ("⟳ Loop"), loop, juce::Justification::centred);
        sigHits.push_back ({ loop, 3, 0 });
    }
    a.removeFromTop (6.0f);

    const int playingRow = proc.seqRow.load();
    const int playingStep = proc.seqStep.load();
    const float rowH = a.getHeight() / (float) juce::jmax<size_t> (1, set.progressions.size());

    for (size_t pi = 0; pi < set.progressions.size(); ++pi)
    {
        const auto& p = set.progressions[pi];
        auto row = a.removeFromTop (rowH).reduced (0.0f, 2.0f);
        const bool playing = playingRow == (int) pi;

        g.setColour (playing ? gold.withAlpha (0.10f) : juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (row, 7.0f);
        row = row.reduced (6.0f, 3.0f);

        // play / stop button + name
        auto head = row.removeFromTop (20.0f);
        auto btn = head.removeFromLeft (20.0f).withSizeKeepingCentre (20.0f, 20.0f);
        g.setColour (playing ? gold : rose);
        g.fillEllipse (btn);
        g.setColour (bg);
        if (playing)
            g.fillRect (btn.withSizeKeepingCentre (7.0f, 7.0f));
        else
        {
            juce::Path tri;
            const auto c = btn.getCentre();
            tri.addTriangle (c.x - 3.0f, c.y - 5.0f, c.x - 3.0f, c.y + 5.0f, c.x + 5.5f, c.y);
            g.fillPath (tri);
        }
        sigHits.push_back ({ btn.expanded (3.0f), 0, (int) pi });

        g.setColour (cream);
        g.setFont (font (12.5f, true));
        g.drawText (u (p.name), head.withTrimmedLeft (8.0f), juce::Justification::centredLeft, true);
        // the whole title line also toggles playback
        sigHits.push_back ({ head, 0, (int) pi });

        row.removeFromTop (3.0f);
        auto chips = row.withHeight (juce::jmin (40.0f, row.getHeight()));
        const int n = (int) p.keys.size();
        const float gap = 4.0f;
        const float cw = (chips.getWidth() - gap * (float) (n - 1)) / (float) juce::jmax (1, n);
        for (int ci = 0; ci < n; ++ci)
        {
            const int slot = p.keys[(size_t) ci];
            auto chip = juce::Rectangle<float> (chips.getX() + (float) ci * (cw + gap), chips.getY(), cw, chips.getHeight());
            const bool lit = (playing && playingStep == ci) || (! playing && slot == pressedSlot);
            const bool diat = engine.chord (slot).diatonic;
            g.setColour (lit ? gold : (diat ? blue : navy.interpolatedWith (cyan, 0.12f)));
            g.fillRoundedRectangle (chip, 6.0f);
            if (! diat && ! lit)
            {
                g.setColour (rose);
                g.drawRoundedRectangle (chip.reduced (0.5f), 6.0f, 1.2f);
            }
            auto t = chip.reduced (3.0f, 3.0f);
            g.setColour (lit ? bg : cream);
            g.setFont (font (11.5f, true));
            g.drawFittedText (u (engine.chordName (slot)), t.removeFromTop (t.getHeight() * 0.56f).toNearestInt(),
                              juce::Justification::centred, 1, 0.55f);
            g.setColour (lit ? bg : (diat ? sand : rose));
            g.setFont (font (9.0f, true));
            g.drawFittedText (u (engine.roman (slot)) + u8 (" · ") + u (ChordEngine::keyLabel (slot)), t.toNearestInt(),
                              juce::Justification::centred, 1, 0.6f);
            sigHits.push_back ({ chip, 1, slot });
        }
    }
}

//==============================================================================
void NoviChordsEditor::paintMapPanel (juce::Graphics& g, juce::Rectangle<float> area)
{
    static const char* titles[] = { "CIRCLE OF FIFTHS", "HARMONIC GRID", "CHORD FLOW" };
    static const char* tabs[]   = { "Circle", "Grid", "Flow" };
    static const char* hints[]  = { "Click a key on the circle to change key",
                                    "Touching triangles share two notes · click to play",
                                    "Home → Away → Tension → Home · click to play" };
    const int view = juce::jlimit (0, 2, proc.mapView);

    drawPanel (g, area, titles[view]);

    for (int i = 0; i < 3; ++i)
    {
        auto t = viewTabs[(size_t) i];
        const bool on = i == view;
        g.setColour (on ? gold : panelEdge.withAlpha (0.6f));
        g.fillRoundedRectangle (t, 9.5f);
        g.setColour (on ? bg : cream);
        g.setFont (font (11.0f, on));
        g.drawText (tabs[i], t, juce::Justification::centred);
    }

    g.setColour (muted);
    g.setFont (font (10.5f));
    g.drawFittedText (u8 (hints[view]), area.withTop (area.getBottom() - 26.0f).reduced (14.0f, 4.0f).toNearestInt(),
                      juce::Justification::centred, 1, 0.8f);

    mapHits.clear();
    if (view == 0)      paintCircle (g, area);
    else if (view == 1) paintGrid (g, mapContent);
    else                paintFlow (g, mapContent);
}

//==============================================================================
// Harmonic grid (Tonnetz): right = up a fifth, up-right = up a major third, down-right = up a minor third.
// Upward triangles are major triads, downward triangles are minor triads.
void NoviChordsEditor::paintGrid (juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (area.toNearestInt());

    const bool minorNow = engine.minorMode();
    const int key = shownSettings.key;
    const float dx = 64.0f, dy = dx * 0.866f;

    auto pcAt = [key] (int c, int r) { return (((key + 7 * c + 4 * r) % 12) + 12) % 12; };
    const juce::Point<float> tonicCentroidOffset { 0.5f * dx, minorNow ? dy / 3.0f : -dy / 3.0f };
    const auto origin = area.getCentre() - tonicCentroidOffset;
    auto pos = [&] (int c, int r) { return juce::Point<float> { origin.x + ((float) c + (float) r * 0.5f) * dx, origin.y - (float) r * dy }; };

    struct Tri
    {
        juce::Path path;
        juce::Point<float> centroid;
        bool major = true;
        int root = 0;
        juce::String roman;
        bool diatonic = false, colour = false, current = false;
        int suggestion = 0, slot = -1;
    };
    std::vector<Tri> tris;

    for (int r = -5; r <= 5; ++r)
        for (int c = -9; c <= 9; ++c)
            for (int major = 0; major < 2; ++major)
            {
                const auto a = pos (c, r), b = pos (c + 1, r);
                const auto d = major ? pos (c, r + 1) : pos (c + 1, r - 1);
                Tri t;
                t.major = major == 1;
                t.root = pcAt (c, r);
                t.centroid = (a + b + d) / 3.0f;
                if (! area.expanded (14.0f).contains (t.centroid))
                    continue;
                t.path.addTriangle (a, b, d);
                tris.push_back (std::move (t));
            }

    // Place each of the 12 playable chords on its nearest matching triangle
    auto nearest = [&] (bool major, int root) -> Tri* {
        Tri* best = nullptr;
        float bestD = 1e9f;
        for (auto& t : tris)
            if (t.major == major && t.root == root
                && area.reduced (14.0f, 10.0f).withTrimmedBottom (14.0f).contains (t.centroid))
            {
                const float dd = t.centroid.getDistanceFrom (area.getCentre());
                if (dd < bestD) { bestD = dd; best = &t; }
            }
        return best;
    };
    auto triFor = [&] (int slot) -> Tri* {
        const auto fam = info (engine.chord (slot).quality).family;
        if (fam == Family::Dim || fam == Family::HalfDim)
            return nullptr;   // diminished chords are not triangles on this grid
        return nearest (majorLike (fam), engine.absoluteRoot (slot));
    };

    for (int slot = 0; slot < 12; ++slot)
        if (auto* t = triFor (slot))
        {
            const auto rn = u (engine.roman (slot));
            if (t->roman.isEmpty()) t->roman = rn;
            else if (! t->roman.contains (rn)) t->roman << " " << rn;
            if (engine.chord (slot).diatonic) t->diatonic = true; else t->colour = true;
            if (slot == currentSlot) { t->current = true; t->slot = slot; }
            if (t->slot < 0 || (t->diatonic && ! engine.chord (t->slot).diatonic)) t->slot = slot;
        }
    for (size_t i = 0; i < suggestions.size(); ++i)
        if (auto* t = triFor (suggestions[i].slot))
            if (t->suggestion == 0) t->suggestion = (int) i + 1;

    // Triangles
    for (auto& t : tris)
    {
        juce::Colour fill = t.major ? navy.interpolatedWith (cyan, 0.13f) : navy.interpolatedWith (cyan, 0.06f);
        if (t.diatonic) fill = blue;
        if (t.current)  fill = gold;
        if (t.slot >= 0 && t.slot == hoverMapSlot) fill = fill.brighter (0.2f);
        g.setColour (fill);
        g.fillPath (t.path);
        g.setColour (bg);
        g.strokePath (t.path, juce::PathStrokeType (1.5f));
        if (t.colour && ! t.current)
        {
            g.setColour (rose);
            auto inset = t.path;
            inset.applyTransform (juce::AffineTransform::scale (0.82f, 0.82f, t.centroid.x, t.centroid.y));
            g.strokePath (inset, juce::PathStrokeType (1.4f));
        }

        const bool marked = t.slot >= 0;
        if (marked)
            mapHits.push_back ({ t.path, t.slot });

        const auto name = u (engine.noteName (t.root)) + (t.major ? "" : "m");
        const float lift = marked ? 5.0f : 0.0f;
        g.setColour (t.current ? bg : (marked ? cream : muted.withAlpha (0.5f)));
        g.setFont (font (marked ? 12.5f : 10.5f, marked));
        g.drawText (name, juce::Rectangle<float> (40.0f, 13.0f).withCentre ({ t.centroid.x, t.centroid.y - lift }), juce::Justification::centred);
        if (marked)
        {
            g.setColour (t.current ? bg : (t.colour && ! t.diatonic ? rose : (t.diatonic ? sand : gold)));
            g.setFont (font (9.0f, true));
            g.drawFittedText (t.roman, juce::Rectangle<float> (36.0f, 11.0f).withCentre ({ t.centroid.x, t.centroid.y + 7.0f }).toNearestInt(),
                              juce::Justification::centred, 1, 0.6f);
        }
        if (t.suggestion > 0)
        {
            const auto bp = t.centroid + juce::Point<float> (17.0f, t.major ? 8.0f : -8.0f);
            auto b = juce::Rectangle<float> (13.0f, 13.0f).withCentre (bp);
            g.setColour (rose);
            g.fillEllipse (b);
            g.setColour (bg);
            g.setFont (font (9.0f, true));
            g.drawText (juce::String (t.suggestion), b, juce::Justification::centred);
        }
    }

    // Note names on the grid points
    for (int r = -5; r <= 5; ++r)
        for (int c = -9; c <= 9; ++c)
        {
            const auto p = pos (c, r);
            if (! area.expanded (6.0f).contains (p)) continue;
            auto dot = juce::Rectangle<float> (17.0f, 17.0f).withCentre (p);
            const bool tonic = pcAt (c, r) == key;
            g.setColour (tonic ? gold : bg);
            g.fillEllipse (dot);
            g.setColour (tonic ? bg : muted);
            g.setFont (font (8.5f, tonic));
            g.drawText (u (engine.noteName (pcAt (c, r))), dot, juce::Justification::centred);
        }

    // axis legend
    g.setColour (panel.withAlpha (0.85f));
    auto legend = area.withTop (area.getBottom() - 16.0f).withWidth (190.0f);
    g.fillRoundedRectangle (legend, 4.0f);
    g.setColour (muted);
    g.setFont (font (9.5f));
    g.drawText (u8 ("→ 5th   ↗ maj 3rd   ↘ min 3rd"), legend.reduced (5.0f, 0.0f), juce::Justification::centredLeft);
}

//==============================================================================
// Chord flow: chords grouped by job — Home (tonic), Away (pre-dominant), Tension (dominant) —
// plus the style's colour chords, with arrows from what's playing to the suggestions.
void NoviChordsEditor::paintFlow (juce::Graphics& g, juce::Rectangle<float> area)
{
    static const char* heads[] = { "HOME", "AWAY", "TENSION" };
    const std::vector<std::vector<int>> columns = { { 0, 9, 4 }, { 5, 2 }, { 7, 11 } };
    const int colourSlots[5] = { 1, 3, 6, 8, 10 };

    std::array<juce::Rectangle<float>, 12> rects {};
    const float colW = area.getWidth() / 3.0f;
    auto header = area.removeFromTop (18.0f);
    auto colourRow = area.removeFromBottom (54.0f);
    area.removeFromBottom (6.0f);

    // headers with flow arrows between them
    for (int i = 0; i < 3; ++i)
    {
        auto h = header.withX (header.getX() + colW * (float) i).withWidth (colW);
        g.setColour (muted);
        g.setFont (font (10.0f, true));
        g.drawText (heads[i], h, juce::Justification::centred);
        if (i < 2)
        {
            g.setColour (muted.withAlpha (0.6f));
            g.drawText (u8 ("→"), h.withX (h.getRight() - 8.0f).withWidth (16.0f), juce::Justification::centred);
        }
    }

    for (int ci = 0; ci < 3; ++ci)
    {
        const auto& col = columns[(size_t) ci];
        const float nodeH = 38.0f, gapY = 12.0f;
        const float total = (float) col.size() * nodeH + (float) (col.size() - 1) * gapY;
        float y = area.getCentreY() - total * 0.5f;
        for (int slot : col)
        {
            rects[(size_t) slot] = { area.getX() + colW * (float) ci + 5.0f, y, colW - 10.0f, nodeH };
            y += nodeH + gapY;
        }
    }

    g.setColour (muted);
    g.setFont (font (9.5f, true));
    g.drawText ("COLOUR CHORDS", colourRow.removeFromTop (14.0f), juce::Justification::centredLeft);
    {
        const float gap = 5.0f;
        const float w = (colourRow.getWidth() - 4.0f * gap) / 5.0f;
        for (int i = 0; i < 5; ++i)
            rects[(size_t) colourSlots[i]] = { colourRow.getX() + (float) i * (w + gap), colourRow.getY() + 2.0f, w, 36.0f };
    }

    // arrows: playing chord -> each suggestion (or Home -> Away -> Tension -> Home when idle)
    auto edgePoint = [] (juce::Rectangle<float> r, juce::Point<float> towards) {
        const auto c = r.getCentre();
        auto d = towards - c;
        const float tx = std::abs (d.x) > 0.001f ? (r.getWidth() * 0.5f) / std::abs (d.x) : 1e9f;
        const float ty = std::abs (d.y) > 0.001f ? (r.getHeight() * 0.5f) / std::abs (d.y) : 1e9f;
        return c + d * juce::jmin (tx, ty);
    };
    auto drawArrow = [&] (int from, int to, juce::Colour col, float thick) {
        const auto a = rects[(size_t) from], b = rects[(size_t) to];
        const auto p0 = edgePoint (a, b.getCentre());
        const auto p1 = edgePoint (b, a.getCentre());
        juce::Path arrow;
        arrow.addArrow ({ p0, p1 }, thick, thick * 4.5f, thick * 4.5f);
        g.setColour (col);
        g.fillPath (arrow);
    };

    if (currentSlot >= 0)
    {
        for (int i = (int) suggestions.size() - 1; i >= 0; --i)
            drawArrow (currentSlot, suggestions[(size_t) i].slot, rose.withAlpha (i == 0 ? 0.95f : 0.45f), i == 0 ? 2.2f : 1.4f);
    }
    else
    {
        drawArrow (0, 5, muted.withAlpha (0.35f), 1.2f);
        drawArrow (5, 7, muted.withAlpha (0.35f), 1.2f);
        drawArrow (7, 0, muted.withAlpha (0.35f), 1.2f);
    }

    std::array<int, 12> rank {};
    for (size_t i = 0; i < suggestions.size(); ++i)
        rank[(size_t) suggestions[i].slot] = (int) i + 1;

    for (int slot = 0; slot < 12; ++slot)
    {
        auto r = rects[(size_t) slot];
        if (r.isEmpty()) continue;
        const auto& c = engine.chord (slot);
        const bool current = slot == currentSlot;

        juce::Colour fill = c.diatonic ? blue : navy.interpolatedWith (cyan, 0.12f);
        if (current) fill = gold;
        if (slot == hoverMapSlot) fill = fill.brighter (0.2f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 7.0f);
        if (! c.diatonic && ! current)
        {
            g.setColour (rose);
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.3f);
        }

        juce::Path hit;
        hit.addRoundedRectangle (r, 7.0f);
        mapHits.push_back ({ hit, slot });

        auto t = r.reduced (4.0f, 3.0f);
        g.setColour (current ? bg : cream);
        g.setFont (font (c.diatonic ? 12.0f : 10.5f, true));
        g.drawFittedText (u (engine.chordName (slot)), t.removeFromTop (t.getHeight() * 0.55f).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
        g.setColour (current ? bg : (c.diatonic ? sand : rose));
        g.setFont (font (9.5f, true));
        g.drawFittedText (u (engine.roman (slot)), t.toNearestInt(), juce::Justification::centred, 1, 0.6f);

        if (rank[(size_t) slot] > 0)
        {
            auto b = juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getRight() - 2.0f, r.getY() + 2.0f });
            g.setColour (rose);
            g.fillEllipse (b);
            g.setColour (bg);
            g.setFont (font (9.0f, true));
            g.drawText (juce::String (rank[(size_t) slot]), b, juce::Justification::centred);
        }
    }
}

void NoviChordsEditor::paintCircle (juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::ignoreUnused (area);
    const auto pi = juce::MathConstants<float>::pi;
    const bool minorNow = engine.minorMode();

    // What sits where: chords of the key (white keys), colour chords, current chord, suggestions
    struct Mark { juce::String roman; bool diatonic = false; bool colour = false; bool current = false; int suggestion = 0; };
    std::array<std::array<Mark, 12>, 2> marks {};

    for (int slot = 0; slot < 12; ++slot)
    {
        const auto& c = engine.chord (slot);
        const auto [ring, idx] = circlePosFor (engine.absoluteRoot (slot), info (c.quality).family);
        auto& m = marks[(size_t) ring][(size_t) idx];
        auto rn = u (engine.roman (slot));
        if (m.roman.isEmpty()) m.roman = rn;
        else if (! m.roman.contains (rn)) m.roman << " " << rn;
        if (c.diatonic) m.diatonic = true; else m.colour = true;
        if (slot == currentSlot) m.current = true;
    }
    for (size_t i = 0; i < suggestions.size(); ++i)
    {
        const int slot = suggestions[i].slot;
        const auto [ring, idx] = circlePosFor (engine.absoluteRoot (slot), info (engine.chord (slot).quality).family);
        auto& m = marks[(size_t) ring][(size_t) idx];
        if (m.suggestion == 0) m.suggestion = (int) i + 1;
    }

    const auto tonicPos = minorNow ? std::pair<int, int> { 1, (((shownSettings.key - 9 + 12) % 12) * 7) % 12 }
                                   : std::pair<int, int> { 0, (shownSettings.key * 7) % 12 };

    for (int ring = 0; ring < 2; ++ring)
    {
        const float r0 = ring == 0 ? rMid : rInner;
        const float r1 = ring == 0 ? rOuter : rMid;
        for (int i = 0; i < 12; ++i)
        {
            const auto& m = marks[(size_t) ring][(size_t) i];
            const bool tonic = tonicPos == std::pair<int, int> { ring, i };
            const bool hover = hoverCircle == std::pair<int, int> { ring, i };

            juce::Path seg;
            seg.addPieSegment (circleCentre.x - r1, circleCentre.y - r1, r1 * 2.0f, r1 * 2.0f,
                               ((float) i - 0.5f) * pi / 6.0f, ((float) i + 0.5f) * pi / 6.0f, r0 / r1);

            juce::Colour fill = ring == 0 ? navy.interpolatedWith (cyan, 0.12f) : navy.interpolatedWith (cyan, 0.06f);
            if (m.diatonic) fill = blue;
            if (m.current)  fill = gold;
            if (hover)      fill = fill.brighter (0.15f);
            g.setColour (fill);
            g.fillPath (seg);

            g.setColour (bg);
            g.strokePath (seg, juce::PathStrokeType (1.5f));

            if (m.colour && ! m.current)
            {
                g.setColour (rose.withAlpha (0.9f));
                juce::Path inset;
                inset.addPieSegment (circleCentre.x - r1 + 3, circleCentre.y - r1 + 3, (r1 - 3) * 2.0f, (r1 - 3) * 2.0f,
                                     ((float) i - 0.42f) * pi / 6.0f, ((float) i + 0.42f) * pi / 6.0f, (r0 + 3) / (r1 - 3));
                g.strokePath (inset, juce::PathStrokeType (1.2f));
            }
            if (tonic)
            {
                g.setColour (gold);
                g.strokePath (seg, juce::PathStrokeType (2.5f));
            }

            // Labels
            const auto textCol = m.current ? bg : (m.diatonic || tonic ? cream : muted);
            const bool hasRoman = m.roman.isNotEmpty();
            auto c = circlePoint (ring, i, 0.0f);
            g.setColour (textCol);
            g.setFont (font (ring == 0 ? 13.0f : 11.5f, m.diatonic || tonic || m.current));
            const float lift = hasRoman ? 5.0f : 0.0f;
            g.drawText (u8 (ring == 0 ? kMajorNames[i] : kMinorNames[i]),
                        juce::Rectangle<float> (60.0f, 16.0f).withCentre ({ c.x, c.y - lift }), juce::Justification::centred);
            if (hasRoman)
            {
                g.setColour (m.current ? bg : (m.colour && ! m.diatonic ? rose : (m.diatonic ? sand : gold)));
                g.setFont (font (9.5f, true));
                g.drawFittedText (m.roman, juce::Rectangle<float> (52.0f, 12.0f).withCentre ({ c.x, c.y + 9.0f }).toNearestInt(),
                                  juce::Justification::centred, 1, 0.6f);
            }
            if (m.suggestion > 0)
            {
                auto bp = circlePoint (ring, i, ring == 0 ? (rOuter - rMid) * 0.5f - 9.0f : (rMid - rInner) * 0.5f - 8.0f);
                const float a = ((float) i + 0.33f) * pi / 6.0f;
                const float rr = std::hypot (bp.x - circleCentre.x, bp.y - circleCentre.y);
                juce::Point<float> p { circleCentre.x + rr * std::sin (a), circleCentre.y - rr * std::cos (a) };
                auto b = juce::Rectangle<float> (14.0f, 14.0f).withCentre (p);
                g.setColour (rose);
                g.fillEllipse (b);
                g.setColour (bg);
                g.setFont (font (9.5f, true));
                g.drawText (juce::String (m.suggestion), b, juce::Justification::centred);
            }
        }
    }

    // key-signature ticks on the outer edge
    g.setFont (font (9.0f));
    g.setColour (muted);
    for (int i = 0; i < 12; ++i)
    {
        if (kSigs[i][0] == 0) continue;
        const float a = (float) i * pi / 6.0f;
        const float rr = rOuter + 11.0f;
        juce::Point<float> p { circleCentre.x + rr * std::sin (a), circleCentre.y - rr * std::cos (a) };
        g.drawText (u8 (kSigs[i]), juce::Rectangle<float> (36.0f, 10.0f).withCentre (p), juce::Justification::centred);
    }

    // centre: key, mode and nearest keys
    g.setColour (panel);
    g.fillEllipse (circleCentre.x - rInner + 2, circleCentre.y - rInner + 2, (rInner - 2) * 2, (rInner - 2) * 2);
    auto inner = juce::Rectangle<float> (rInner * 1.7f, rInner * 1.5f).withCentre (circleCentre);
    g.setColour (cream);
    g.setFont (font (22.0f, true));
    g.drawText (u (engine.noteName (shownSettings.key)) + (minorNow ? "m" : ""), inner.removeFromTop (inner.getHeight() * 0.42f),
                juce::Justification::centredBottom);
    g.setColour (gold);
    g.setFont (font (10.5f, true));
    juce::String mode = u8 (scaleName (shownSettings.scale)).upToFirstOccurrenceOf (" (", false, false);
    g.drawText (mode, inner.removeFromTop (14.0f), juce::Justification::centred);
    g.setColour (muted);
    g.setFont (font (9.5f));
    const int k = shownSettings.key;
    const juce::String rel = minorNow ? u8 ("rel. ") + u (engine.noteName (k + 3))
                                      : u8 ("rel. ") + u (engine.noteName (k + 9)) + "m";
    g.drawText (rel, inner.removeFromTop (13.0f), juce::Justification::centred);
    g.drawText (u8 ("◀ ") + u (engine.noteName (k + 5)) + "  " + u (engine.noteName (k + 7)) + u8 (" ▶"),
                inner.removeFromTop (13.0f), juce::Justification::centred);
}

//==============================================================================
void NoviChordsEditor::paintRecorder (juce::Graphics& g, juce::Rectangle<float> area)
{
    drawPanel (g, area, "CHORD RECORDER");
    const bool rec = proc.isRecording();

    // status line
    auto status = juce::Rectangle<float> (area.getX() + 14.0f, (float) recButton.getBottom() + 4.0f, area.getWidth() - 28.0f, 18.0f);
    double beats = 0.0;
    for (auto& c : take) beats = juce::jmax (beats, c.end < 0.0 ? c.start + 1.0 : c.end);
    const double bars = beats / 4.0;

    if (rec)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 450) % 2 == 0;
        g.setColour (blink ? recRed : recRed.withAlpha (0.35f));
        g.fillEllipse (status.getX(), status.getCentreY() - 5.0f, 10.0f, 10.0f);
        g.setColour (cream);
        g.setFont (font (12.5f, true));
        g.drawText (take.empty() ? u8 ("Recording — play some chords")
                                 : u8 ("Recording · ") + juce::String ((int) take.size()) + (take.size() == 1 ? " chord" : " chords"),
                    status.withTrimmedLeft (16.0f), juce::Justification::centredLeft);
    }
    else if (! take.empty())
    {
        g.setColour (green);
        g.setFont (font (12.5f, true));
        g.drawText (u8 ("✓ MIDI captured · ") + juce::String ((int) take.size()) + " chords · "
                    + juce::String (bars, bars < 10 ? 1 : 0) + " bars @ " + juce::String (juce::roundToInt (proc.getTakeBpm())) + " BPM",
                    status, juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (muted);
        g.setFont (font (12.0f));
        g.drawText (u8 ("Press ● Rec, play chords, then Stop"), status, juce::Justification::centredLeft);
    }

    // mini piano roll
    g.setColour (bg);
    g.fillRoundedRectangle (rollArea, 6.0f);
    if (! take.empty())
    {
        int lo = 127, hi = 0;
        for (auto& c : take) for (int n : c.notes) { lo = juce::jmin (lo, n); hi = juce::jmax (hi, n); }
        const float span = (float) juce::jmax (12, hi - lo + 1);
        const double total = juce::jmax (4.0, std::ceil (beats / 4.0) * 4.0);
        auto inner = rollArea.reduced (6.0f, 6.0f);

        // bar lines
        g.setColour (panelEdge.withAlpha (0.8f));
        for (double b = 0.0; b <= total + 0.001; b += 4.0)
        {
            const float x = inner.getX() + (float) (b / total) * inner.getWidth();
            g.drawVerticalLine (juce::roundToInt (x), inner.getY(), inner.getBottom());
        }

        const float noteH = juce::jmax (1.5f, inner.getHeight() / span);
        for (size_t i = 0; i < take.size(); ++i)
        {
            const auto& c = take[i];
            const double end = c.end < 0.0 ? c.start + 0.5 : c.end;
            const float x0 = inner.getX() + (float) (c.start / total) * inner.getWidth();
            const float x1 = inner.getX() + (float) (end / total) * inner.getWidth();
            const auto col = (i % 2 == 0 ? gold : rose).withAlpha (c.end < 0.0 ? 0.6f : 0.95f);
            g.setColour (col);
            for (size_t k = 0; k < c.notes.size(); ++k)
            {
                const int n = c.notes[k];
                const double off = k < c.offsets.size() ? c.offsets[k] : 0.0;
                const float xs = inner.getX() + (float) ((c.start + off) / total) * inner.getWidth();
                const float vel = k < c.velocities.size() ? (float) c.velocities[k] / 127.0f : 0.8f;
                const float y = inner.getBottom() - ((float) (n - lo) + 1.0f) / span * inner.getHeight();
                g.setColour (col.withMultipliedAlpha (0.45f + 0.55f * vel));
                g.fillRoundedRectangle (xs, y, juce::jmax (2.0f, x1 - xs - 1.0f), juce::jmax (1.5f, noteH - 0.5f), 1.0f);
            }
            if (x1 - x0 > 26.0f)
            {
                g.setColour (cream);
                g.setFont (font (9.5f, true));
                g.drawText (c.name, juce::Rectangle<float> (x0 + 2.0f, inner.getY(), x1 - x0 - 2.0f, 11.0f),
                            juce::Justification::centredLeft, true);
            }
        }
    }
    else
    {
        g.setColour (muted.withAlpha (0.6f));
        g.setFont (font (11.0f));
        g.drawText ("No MIDI captured yet", rollArea, juce::Justification::centred);
    }

    // drag strip
    const bool canDrag = ! take.empty() && ! rec;
    g.setColour (canDrag ? green.withAlpha (0.14f) : panelEdge.withAlpha (0.25f));
    g.fillRoundedRectangle (dragStrip, 8.0f);
    juce::Path dash;
    dash.addRoundedRectangle (dragStrip.reduced (1.0f), 8.0f);
    juce::Path dashed;
    const float pattern[] = { 5.0f, 4.0f };
    juce::PathStrokeType (1.3f).createDashedStroke (dashed, dash, pattern, 2);
    g.setColour (canDrag ? green : muted.withAlpha (0.5f));
    g.fillPath (dashed);

    auto t = dragStrip.reduced (12.0f, 6.0f);
    g.setColour (canDrag ? cream : muted);
    g.setFont (font (14.0f, true));
    g.drawText (u8 ("⇣  Drag MIDI into FL Studio"), t.removeFromTop (t.getHeight() * 0.55f), juce::Justification::centredBottom);
    g.setColour (canDrag ? muted.brighter (0.2f) : muted.withAlpha (0.6f));
    g.setFont (font (10.5f));
    g.drawText (canDrag ? "drop on a channel, the piano roll or the playlist" : "record some chords first",
                t, juce::Justification::centredTop);

    if (recorderMessage.isNotEmpty())
    {
        g.setColour (muted);
        g.setFont (font (10.5f));
        g.drawFittedText (recorderMessage, saveButton.getBounds().withX ((int) area.getX() + 14)
                                                .withRight (saveButton.getX() - 8),
                          juce::Justification::centredLeft, 1, 0.8f);
    }
}

//==============================================================================
// Chord Map page — laid out like the ChordMaps 2 screen:
// key grid · IV / iii · VI · ii · V · I chord blocks · two-note interval pads · repeat pads + modes
int NoviChordsEditor::mapTonic() const
{
    // The map is a major-key map; a minor key uses its relative major's map.
    return engine.minorMode() ? (shownSettings.key + 3) % 12 : shownSettings.key;
}

int NoviChordsEditor::intervalPitch (int step) const
{
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 };
    const int oct = juce::roundToInt (proc.apvts.getRawParameterValue (ParamID::octave)->load());
    const int octStep = step >= 0 ? step / 7 : -((6 - step) / 7);
    const int deg = ((step % 7) + 7) % 7;
    return juce::jlimit (0, 127, 48 + 12 * oct + mapTonic() + 12 * octStep + major[deg]);
}

void NoviChordsEditor::layoutMap()
{
    using Q = Quality;
    mapCells.clear();
    auto content = juce::Rectangle<float> (20.0f, 136.0f, (float) W - 40.0f, (float) H - 136.0f - 14.0f);
    auto left = content.removeFromLeft (content.getWidth() * 0.675f);
    content.removeFromLeft (14.0f);
    auto right = content;

    const float uw = left.getWidth() / 7.0f, uh = left.getHeight() / 9.0f;
    auto cellAt = [&] (float col, float row, float wUnits = 1.0f, float hUnits = 1.0f) {
        return juce::Rectangle<float> (left.getX() + col * uw, left.getY() + row * uh, wUnits * uw, hUnits * uh).reduced (2.5f);
    };
    auto chord = [&] (float col, float row, int semis, Q q, const char* label, bool big, bool teal, float wUnits = 1.0f) {
        MapCell c; c.r = cellAt (col, row, wUnits); c.kind = 1; c.a = semis; c.q = q;
        c.label = juce::String::fromUTF8 (label); c.big = big; c.teal = teal;
        mapCells.push_back (c);
    };

    // Key grid (top-left, 3 rows tall): major | relative minor | relative minor | major
    {
        static const char* majL[]  = { "F", "B♭", "E♭", "A♭", "D♭", "G♭" };
        static const int   majLp[] = { 5, 10, 3, 8, 1, 6 };
        static const char* minL[]  = { "Dm", "Gm", "Cm", "Fm", "B♭m", "E♭m" };
        static const int   minLp[] = { 2, 7, 0, 5, 10, 3 };
        static const char* minR[]  = { "Am", "Em", "Bm", "F♯m", "C♯m", "G♯m" };
        static const int   minRp[] = { 9, 4, 11, 6, 1, 8 };
        static const char* majR[]  = { "C", "G", "D", "A", "E", "B" };
        static const int   majRp[] = { 0, 7, 2, 9, 4, 11 };
        const auto grid = juce::Rectangle<float> (left.getX(), left.getY(), 3.5f * uw, 3.0f * uh);
        const float rh = grid.getHeight() / 6.0f;
        const float wMaj = grid.getWidth() * 2.0f / 6.0f, wMin = grid.getWidth() / 6.0f;
        for (int r = 0; r < 6; ++r)
        {
            float x = grid.getX();
            const float y = grid.getY() + rh * (float) r;
            auto key = [&] (float w, const char* label, int pc, bool minor) {
                MapCell c; c.r = juce::Rectangle<float> (x, y, w, rh).reduced (2.5f); c.kind = 0; c.a = pc; c.b = minor ? 1 : 0;
                c.label = juce::String::fromUTF8 (label);
                mapCells.push_back (c);
                x += w;
            };
            key (wMaj, majL[r], majLp[r], false);
            key (wMin, minL[r], minLp[r], true);
            key (wMin, minR[r], minRp[r], true);
            key (wMaj, majR[r], majRp[r], false);
        }
    }

    // IV block (2 rows) and iii block, to the right of the key grid
    chord (3.5f, 0, 5, Q::Maj,     "IV",   true,  false, 1.5f);
    chord (5.0f, 0, 5, Q::Sus2,    "sus2", false, false);
    chord (6.0f, 0, 5, Q::Min6,    "m6",   false, false);
    chord (3.5f, 1, 5, Q::Maj7,    "M7",   false, false, 1.5f);
    chord (5.0f, 1, 5, Q::Maj9,    "M9",   false, false);
    chord (6.0f, 1, 5, Q::MinMaj7, "mM7",  false, false);
    chord (3.5f, 2, 4, Q::Min,     "iii",  true,  true, 1.5f);
    chord (5.0f, 2, 4, Q::Min7,    "m7",   false, true);
    chord (6.0f, 2, 4, Q::Min9,    "m9",   false, true);

    // VI (major: the secondary dominant of ii)
    chord (0, 3, 9, Q::Maj,      "VI",    true,  false);
    chord (1, 3, 9, Q::Add9,     "add2",  false, false);
    chord (2, 3, 9, Q::Sus2,     "sus2",  false, false);
    chord (3, 3, 9, Q::Sus4,     "sus4",  false, false);
    chord (4, 3, 9, Q::Dom7,     "7",     false, false);
    chord (5, 3, 9, Q::Dom7b5,   "7♭5",   false, false);
    chord (6, 3, 9, Q::Dom7s5,   "7♯5",   false, false);
    chord (0, 4, 9, Q::Dom7sus4, "7sus4", false, false);
    chord (1, 4, 9, Q::Dom9sus4, "9sus4", false, false);
    chord (2, 4, 9, Q::Dom7b9,   "7♭9",   false, false);
    chord (3, 4, 9, Q::Dom7b9s5, "7♭9♯5", false, false);
    chord (4, 4, 9, Q::Dom9,     "9",     false, false);
    chord (5, 4, 9, Q::Dom9b5,   "9♭5",   false, false);
    chord (6, 4, 9, Q::Dom9s5,   "9♯5",   false, false);

    // ii
    chord (0, 5, 2, Q::Min,      "ii",    true,  true);
    chord (1, 5, 2, Q::Sus2,     "sus2",  false, true);
    chord (2, 5, 2, Q::Sus4,     "sus4",  false, true);
    chord (3, 5, 2, Q::Min6,     "m6",    false, true);
    chord (4, 5, 2, Q::Min7,     "m7",    false, true);
    chord (5, 5, 2, Q::Min9,     "m9",    false, true);
    chord (6, 5, 2, Q::HalfDim7, "m7♭5",  false, true);

    // V (2 rows)
    chord (0, 6, 7, Q::Maj,      "V",     true,  false);
    chord (1, 6, 7, Q::Sus2,     "sus2",  false, false);
    chord (2, 6, 7, Q::Sus4,     "sus4",  false, false);
    chord (3, 6, 7, Q::Maj6,     "6",     false, false);
    chord (4, 6, 7, Q::Dom9,     "9",     false, false);
    chord (5, 6, 7, Q::Dom9b5,   "9♭5",   false, false);
    chord (6, 6, 7, Q::Dom9s5,   "9♯5",   false, false);
    chord (0, 7, 7, Q::Dom7,     "7",     false, false);
    chord (1, 7, 7, Q::Dom7sus4, "7sus4", false, false);
    chord (2, 7, 7, Q::Dom9sus4, "9sus4", false, false);
    chord (3, 7, 7, Q::Dom7b9,   "7♭9",   false, false);
    chord (4, 7, 7, Q::Dom13sus, "13sus4", false, false);
    chord (5, 7, 7, Q::Dom13b9,  "13♭9",  false, false);
    chord (6, 7, 7, Q::SixNine,  "6/9",   false, false);

    // I
    chord (0, 8, 0, Q::Maj,      "I",     true,  true);
    chord (1, 8, 0, Q::Sus2,     "sus2",  false, true);
    chord (2, 8, 0, Q::Sus4,     "sus4",  false, true);
    chord (3, 8, 0, Q::Maj6,     "6",     false, true);
    chord (4, 8, 0, Q::Maj7,     "M7",    false, true);
    chord (5, 8, 0, Q::Maj9,     "M9",    false, true);
    chord (6, 8, 0, Q::SixNine,  "6/9",   false, true);

    // Right side: two-note interval pads (10 rows x 4: 3rd, 4th, 5th, 6th), descending in pitch
    auto ints = right.removeFromTop (right.getHeight() * 0.615f);
    right.removeFromTop (10.0f);
    {
        const float rh = ints.getHeight() / 10.0f, cw = ints.getWidth() / 4.0f;
        for (int r = 0; r < 10; ++r)
        {
            const int lo = 11 - r;   // scale step of the lower note (11 = degree 5, an octave up)
            for (int c = 0; c < 4; ++c)
            {
                const int hi = lo + 2 + c;
                MapCell m; m.kind = 2; m.a = lo; m.b = hi;
                m.r = juce::Rectangle<float> (ints.getX() + cw * (float) c, ints.getY() + rh * (float) r, cw, rh).reduced (2.0f);
                m.label = juce::String (((lo % 7) + 7) % 7 + 1) + " - " + juce::String ((hi % 7 + 7) % 7 + 1);
                mapCells.push_back (m);
            }
        }
    }

    // Repeat area: 4 single hits, 3 double hits, 2 triplet hits, then CHORD / ARP / BASS / STR
    {
        const float rh = right.getHeight() / 5.0f;
        for (int row = 0; row < 3; ++row)
        {
            const int count = 4 - row;
            auto band = right.removeFromTop (rh);
            const float cw = band.getWidth() / (float) count;
            for (int i = 0; i < count; ++i)
            {
                MapCell m; m.kind = 3; m.a = row + 1;
                m.r = juce::Rectangle<float> (band.getX() + cw * (float) i, band.getY(), cw, rh).reduced (2.0f);
                mapCells.push_back (m);
            }
        }
        static const char* modes[] = { "CHORD", "ARP", "BASS", "STR" };
        for (int row = 0; row < 2; ++row)
        {
            auto band = right.removeFromTop (rh);
            auto wide = band.removeFromLeft (band.getWidth() * 0.6f);
            for (int i = 0; i < 2; ++i)
            {
                MapCell m; m.kind = 4; m.a = row * 2 + i;
                m.r = (i == 0 ? wide : band).reduced (2.0f);
                m.label = modes[row * 2 + i];
                mapCells.push_back (m);
            }
        }
    }
}

bool NoviChordsEditor::mapMouseDown (juce::Point<float> p)
{
    for (int i = 0; i < (int) mapCells.size(); ++i)
    {
        const auto& c = mapCells[(size_t) i];
        if (! c.r.contains (p)) continue;

        if (c.kind == 0)
        {
            proc.setKeyAndScale (c.a, c.b ? Scale::Aeolian : Scale::Ionian);
            refreshEngine();
        }
        else if (c.kind == 1)
        {
            Chord ch;
            ch.root = ((mapTonic() + c.a - shownSettings.key) % 12 + 12) % 12;
            ch.quality = c.q;
            ch.diatonic = true;
            const int oct = juce::roundToInt (proc.apvts.getRawParameterValue (ParamID::octave)->load());
            auto notes = engine.voiceChord (ch, juce::jlimit (36, 96, 60 + 12 * oct), {}, false).all();
            std::sort (notes.begin(), notes.end());

            // Four vertical strips per chord: left = the voicing as set, each strip to the right
            // keeps the bass and lifts the upper notes one inversion higher.
            const int strip = juce::jlimit (0, 3, (int) ((p.x - c.r.getX()) / (c.r.getWidth() / 4.0f)));
            if (notes.size() >= 3)
            {
                std::vector<int> upper (notes.begin() + 1, notes.end());
                for (int k = 0; k < strip; ++k)
                {
                    auto lowest = std::min_element (upper.begin(), upper.end());
                    *lowest += 12;
                    while (std::count (upper.begin(), upper.end(), *lowest) > 1) *lowest += 12;
                }
                std::sort (upper.begin(), upper.end());
                notes.resize (1);
                notes.insert (notes.end(), upper.begin(), upper.end());
                for (auto& n : notes) n = juce::jlimit (0, 127, n);
            }
            pressedStrip = strip;
            mapNowName = u (engine.chordNameOf (ch));
            static const char* stripNames[] = { "", u8" · inv 1", u8" · inv 2", u8" · inv 3" };
            const juce::String displayName = mapNowName + juce::String::fromUTF8 (stripNames[strip]);
            juce::StringArray nn;
            for (int n : notes) nn.add (noteWithOctave (n));
            mapNowNotes = nn.joinIntoString ("  ");
            proc.playNotes (1, notes, mapNowName, true);
            mapNowName = displayName;
            pressedCell = i;
        }
        else if (c.kind == 2)
        {
            const int lo = intervalPitch (c.a), hi = intervalPitch (c.b);
            mapNowName = u (engine.noteName (lo)) + juce::String::fromUTF8 ("–") + u (engine.noteName (hi));
            mapNowNotes = noteWithOctave (lo) + "  " + noteWithOctave (hi);
            proc.playNotes (2, { lo, hi }, mapNowName, true);
            pressedCell = i;
        }
        else if (c.kind == 3)
        {
            std::vector<int> mem;
            const int n = proc.lastNoteCount.load();
            for (int k = 0; k < n; ++k) mem.push_back (proc.lastNotes[(size_t) k].load());
            if (! mem.empty())
                proc.repeatHits (mem, memoryName.isNotEmpty() ? memoryName : juce::String ("Repeat"), c.a, proc.repeatMode);
            flashCell = i;
            flashUntil = juce::Time::getMillisecondCounter() + 160;
        }
        else if (c.kind == 4)
        {
            proc.repeatMode = c.a;
        }
        repaint();
        return true;
    }
    return false;
}

void NoviChordsEditor::paintMapPage (juce::Graphics& g)
{
    const auto plate     = navy.darker (0.2f);
    const auto blockBlue = indigo.interpolatedWith (juce::Colours::white, 0.22f);
    const auto blockTeal = cyan.interpolatedWith (navy, 0.35f);
    const auto keyGrey   = sand.interpolatedWith (navy, 0.35f);
    const auto slate     = navy.interpolatedWith (cyan, 0.16f);

    // control strip status: now playing + recorder
    {
        auto st = juce::Rectangle<float> ((float) clearButton.getRight() + 14.0f, 80.0f, dragStrip.getX() - (float) clearButton.getRight() - 24.0f, 46.0f);
        g.setColour (cream);
        g.setFont (font (14.0f, true));
        g.drawText (mapNowName.isNotEmpty() ? juce::String::fromUTF8 ("▶ ") + mapNowName : juce::String ("Tap a chord"), st.removeFromTop (20.0f),
                    juce::Justification::centredLeft, true);
        g.setColour (muted);
        g.setFont (font (11.0f));
        juce::String recTxt;
        if (proc.isRecording()) recTxt = juce::String::fromUTF8 ("● Recording · ") + juce::String ((int) take.size()) + " chords";
        else if (! take.empty()) recTxt = juce::String::fromUTF8 ("✓ MIDI captured · ") + juce::String ((int) take.size()) + " chords";
        else recTxt = mapNowNotes;
        g.setColour (proc.isRecording() ? recRed : muted);
        g.drawText (recTxt, st, juce::Justification::centredLeft, true);

        const bool canDrag = ! take.empty() && ! proc.isRecording();
        g.setColour (canDrag ? green.withAlpha (0.18f) : panelEdge.withAlpha (0.25f));
        g.fillRoundedRectangle (dragStrip, 8.0f);
        g.setColour (canDrag ? green : muted.withAlpha (0.5f));
        g.drawRoundedRectangle (dragStrip.reduced (0.5f), 8.0f, 1.2f);
        g.setFont (font (13.0f, true));
        g.drawText (juce::String::fromUTF8 ("⇣  Drag MIDI into FL"), dragStrip, juce::Justification::centred);
    }

    // background plates
    {
        float minX = 1e9f, minY = 1e9f, maxX = 0, maxY = 0;
        for (auto& c : mapCells) { minX = juce::jmin (minX, c.r.getX()); minY = juce::jmin (minY, c.r.getY()); maxX = juce::jmax (maxX, c.r.getRight()); maxY = juce::jmax (maxY, c.r.getBottom()); }
        g.setColour (plate);
        g.fillRoundedRectangle (juce::Rectangle<float> (minX, minY, maxX - minX, maxY - minY).expanded (5.0f), 6.0f);
    }

    const bool minorNow = engine.minorMode();
    const bool flashing = juce::Time::getMillisecondCounter() < flashUntil;

    for (int i = 0; i < (int) mapCells.size(); ++i)
    {
        const auto& c = mapCells[(size_t) i];
        const bool pressed = i == pressedCell || (flashing && i == flashCell);
        juce::Colour fill;
        juce::Colour text = cream;
        float fontSize = 20.0f;

        if (c.kind == 0)
        {
            const bool sel = c.a == shownSettings.key && (c.b == 1) == minorNow;
            fill = sel ? gold : keyGrey;
            text = sel ? bg : cream;
            fontSize = c.b ? 17.0f : 26.0f;
        }
        else if (c.kind == 1)
        {
            fill = c.teal ? blockTeal : blockBlue;
            fontSize = c.big ? (c.r.getHeight() * 0.78f) : 19.0f;
            text = c.big ? cream.withAlpha (0.82f) : cream;
        }
        else
        {
            fill = slate;
            if (c.kind == 4 && c.a == proc.repeatMode) { fill = gold; text = bg; }
            fontSize = c.kind == 2 ? 15.0f : 15.0f;
        }
        if (pressed && c.kind != 1) { fill = gold; text = bg; }

        if (c.kind == 1 && i == pressedCell)
        {
            // only the pressed strip lights up
            g.setColour (c.teal ? blockTeal : blockBlue);
            g.fillRoundedRectangle (c.r, 4.0f);
            const float sw = c.r.getWidth() / 4.0f;
            g.setColour (gold);
            g.fillRoundedRectangle (c.r.withX (c.r.getX() + sw * (float) pressedStrip).withWidth (sw), 3.0f);
            text = cream;
        }
        else
        {
            g.setColour (fill);
            g.fillRoundedRectangle (c.r, 4.0f);
        }
        if (c.kind == 1)
        {
            // the four vertical strips, as on the ChordMaps screen
            const float sw = c.r.getWidth() / 4.0f;
            for (int k = 1; k < 4; ++k)
            {
                const float x = c.r.getX() + sw * (float) k;
                g.setColour (juce::Colours::black.withAlpha (0.16f));
                g.fillRect (x - 1.0f, c.r.getY() + 2.0f, 1.0f, c.r.getHeight() - 4.0f);
                g.setColour (juce::Colours::white.withAlpha (0.10f));
                g.fillRect (x, c.r.getY() + 2.0f, 1.0f, c.r.getHeight() - 4.0f);
            }
        }
        g.setColour (fill.brighter (0.25f).withAlpha (0.6f));
        g.drawRoundedRectangle (c.r.reduced (0.5f), 4.0f, 1.0f);

        if (c.kind == 3)
        {
            // note glyphs: one, two or three quarter notes
            const float h = c.r.getHeight() * 0.62f;
            const float headW = h * 0.36f, headH = h * 0.26f;
            const float spacing = headW * 1.45f;
            const float startX = c.r.getCentreX() - spacing * (float) (c.a - 1) * 0.5f;
            g.setColour (text);
            for (int k = 0; k < c.a; ++k)
            {
                const float cx = startX + spacing * (float) k;
                const float by = c.r.getCentreY() + h * 0.36f;
                juce::Path head;
                head.addEllipse (cx - headW * 0.5f, by - headH * 0.5f, headW, headH);
                head.applyTransform (juce::AffineTransform::rotation (-0.45f, cx, by));
                g.fillPath (head);
                g.fillRect (cx + headW * 0.36f, by - h * 0.78f, 1.8f, h * 0.78f);
            }
            continue;
        }

        g.setColour (text);
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), fontSize, juce::Font::plain)));
        g.drawFittedText (c.label, c.r.reduced (3.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }

    // chord name hint on the pressed cell
    if (pressedCell >= 0 && mapCells[(size_t) pressedCell].kind == 1)
    {
        const auto& c = mapCells[(size_t) pressedCell];
        g.setColour (cream);
        g.setFont (font (11.0f, true));
        g.drawText (mapNowName, c.r.reduced (4.0f, 2.0f), juce::Justification::bottomRight, true);
    }
}
