#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace neo;

static juce::StringArray namesOf (int count, const char* (*fn) (int))
{
    juce::StringArray a;
    for (int i = 0; i < count; ++i) a.add (juce::String::fromUTF8 (fn (i)));
    return a;
}

juce::AudioProcessorValueTreeState::ParameterLayout NoviChordsProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    StringArray keys { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };

    // Parameter version 2: new scale list and style list.
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::key, 2 }, "Key", keys, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::scale, 2 }, "Scale",
            namesOf ((int) Scale::Count, [] (int i) { return scaleName ((Scale) i); }), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::style, 2 }, "Style",
            namesOf ((int) Style::Count, [] (int i) { return styleName ((Style) i); }), (int) Style::NeoSoul));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::complexity, 2 }, "Complexity",
            namesOf ((int) Complexity::Count, [] (int i) { return complexityName ((Complexity) i); }), (int) Complexity::Lush));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::voicing, 2 }, "Voicing",
            namesOf ((int) Voicing::Count, [] (int i) { return voicingName ((Voicing) i); }), 0));
    // Off by default so a key always plays the exact same voicing.
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::voiceLead, 2 }, "Smooth Voice Leading", false));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::octave, 2 }, "Octave", -2, 2, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::strum, 2 }, "Strum",
            NormalisableRange<float> (0.0f, 120.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::humanize, 2 }, "Humanize",
            NormalisableRange<float> (0.0f, 40.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")));
    return l;
}

NoviChordsProcessor::NoviChordsProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NoviChords", createLayout())
{
    pKey        = apvts.getRawParameterValue (ParamID::key);
    pScale      = apvts.getRawParameterValue (ParamID::scale);
    pStyle      = apvts.getRawParameterValue (ParamID::style);
    pComplexity = apvts.getRawParameterValue (ParamID::complexity);
    pVoicing    = apvts.getRawParameterValue (ParamID::voicing);
    pVoiceLead  = apvts.getRawParameterValue (ParamID::voiceLead);
    pOctave     = apvts.getRawParameterValue (ParamID::octave);
    pStrum      = apvts.getRawParameterValue (ParamID::strum);
    pHumanize   = apvts.getRawParameterValue (ParamID::humanize);

    for (auto& n : lastNotes) n.store (0);
    pending.reserve (256);
    startTimerHz (30);
}

NoviChordsProcessor::~NoviChordsProcessor()
{
    stopTimer();
}

Settings NoviChordsProcessor::currentSettings() const
{
    Settings s;
    s.key        = juce::roundToInt (pKey->load());
    s.scale      = (Scale) juce::roundToInt (pScale->load());
    s.style      = (Style) juce::roundToInt (pStyle->load());
    s.complexity = (Complexity) juce::roundToInt (pComplexity->load());
    s.voicing    = (Voicing) juce::roundToInt (pVoicing->load());
    s.recipeA    = activeRecipeA.load();
    s.recipeB    = activeRecipeB.load();
    return s;
}

void NoviChordsProcessor::setKeyAndScale (int key, Scale scale)
{
    auto set = [this] (const char* id, int index) {
        auto* p = apvts.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        p->endChangeGesture();
    };
    set (ParamID::key, ((key % 12) + 12) % 12);
    set (ParamID::scale, (int) scale);
}

bool NoviChordsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
        && layouts.getMainInputChannelSet().isDisabled();
}

void NoviChordsProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    pending.clear();
    for (auto& h : held) h = Held {};
    for (auto& ch : refCount) ch.fill (0);
    lastUpper.clear();
    seqActive = false;
    seqNote = -1;
    scheduled.clear();
    scheduled.reserve (512);
    for (auto& h : customHeld) h = CustomHeld {};
    seqRow.store (-1);
    seqStep.store (-1);
}

//==============================================================================
// Progression player
void NoviChordsProcessor::playProgression (int rowId, const std::vector<int>& slots, double beatsPerChord, bool loop)
{
    playSteps (rowId, slots, std::vector<double> (slots.size(), beatsPerChord), loop);
}

void NoviChordsProcessor::playSteps (int rowId, const std::vector<int>& slots, const std::vector<double>& beats, bool loop)
{
    {
        const juce::SpinLock::ScopedLockType sl (seqLock);
        seqReqCount = juce::jmin ((int) slots.size(), (int) seqReqSlots.size());
        for (int i = 0; i < seqReqCount; ++i)
        {
            seqReqSlots[(size_t) i] = ((slots[(size_t) i] % 12) + 12) % 12;
            seqReqBeats[(size_t) i] = juce::jmax (0.25, i < (int) beats.size() ? beats[(size_t) i] : 4.0);
        }
        seqReqLoop = loop;
    }
    seqRow.store (rowId);
    seqStep.store (-1);
    seqStartReq.store (true);
}

//==============================================================================
// Chord Map page: explicit chords, intervals and repeat hits
static void copyName (std::array<char, 40>& dst, const juce::String& name)
{
    dst.fill (0);
    name.copyToUTF8 (dst.data(), dst.size() - 1);
}

void NoviChordsProcessor::pushCustom (const CustomEvent& e)
{
    const juce::SpinLock::ScopedLockType lock (customWriteLock);
    auto scope = customFifo.write (1);
    if (scope.blockSize1 > 0) customBuf[(size_t) scope.startIndex1] = e;
    else if (scope.blockSize2 > 0) customBuf[(size_t) scope.startIndex2] = e;
}

void NoviChordsProcessor::playNotes (int id, const std::vector<int>& notes, const juce::String& name, bool on)
{
    CustomEvent e;
    e.type = on ? 0 : 1;
    e.id = id;
    e.count = juce::jmin ((int) notes.size(), 16);
    for (int i = 0; i < e.count; ++i) e.notes[(size_t) i] = juce::jlimit (0, 127, notes[(size_t) i]);
    copyName (e.name, name);
    pushCustom (e);
}

void NoviChordsProcessor::repeatHits (const std::vector<int>& notes, const juce::String& name, int hits, int mode)
{
    if (notes.empty()) return;
    CustomEvent e;
    e.type = 2;
    e.count = juce::jmin ((int) notes.size(), 16);
    for (int i = 0; i < e.count; ++i) e.notes[(size_t) i] = juce::jlimit (0, 127, notes[(size_t) i]);
    std::sort (e.notes.begin(), e.notes.begin() + e.count);
    e.hits = juce::jlimit (1, 3, hits);
    e.mode = juce::jlimit (0, 3, mode);
    copyName (e.name, name);
    pushCustom (e);
}

void NoviChordsProcessor::customOn (const CustomEvent& ev, juce::MidiBuffer& out, int pos, juce::int64 time)
{
    customOff (ev.id, out, pos, time);
    CustomHeld* slotPtr = nullptr;
    for (auto& h : customHeld) if (! h.active) { slotPtr = &h; break; }
    if (slotPtr == nullptr) return;

    const double strumSamples = pStrum->load() / 1000.0 * sr;
    const float human = pHumanize->load() / 100.0f;
    std::array<int, 16> vels {};
    std::array<double, 16> delays {};

    auto& h = *slotPtr;
    h.active = true; h.id = ev.id; h.count = ev.count; h.notes = ev.notes;
    for (int i = 0; i < ev.count; ++i)
    {
        const int note = ev.notes[(size_t) i];
        const float jitter = 1.0f + human * (rng.nextFloat() * 2.0f - 1.0f);
        const int vel = juce::jlimit (1, 127, juce::roundToInt (100.0f * jitter));
        vels[(size_t) i] = vel;
        delays[(size_t) i] = strumSamples * (double) i / sr;
        if (refCount[1][(size_t) note]++ > 0)
            out.addEvent (juce::MidiMessage::noteOff (1, note), pos);
        auto msg = juce::MidiMessage::noteOn (1, note, (juce::uint8) vel);
        const auto delay = (juce::int64) std::llround (strumSamples * (double) i);
        if (delay == 0) out.addEvent (msg, pos);
        else pending.push_back ({ time + delay, msg, 1000 + ev.id });
    }

    lastSlot.store (-2);   // a Chord Map chord (not a keyboard slot)
    const int c = juce::jmin (ev.count, (int) lastNotes.size());
    for (int i = 0; i < c; ++i) lastNotes[(size_t) i].store (ev.notes[(size_t) i]);
    lastNoteCount.store (c);
    playCounter.fetch_add (1);

    if (recording.load())
    {
        CaptureEvent e;
        e.on = true; e.inputNote = 1000 + ev.id; e.velocity = 100; e.custom = true; e.name = ev.name;
        e.count = ev.count; e.notes = ev.notes; e.vels = vels; e.delaySec = delays; e.seconds = (double) time / sr;
        pushCapture (e);
    }
}

void NoviChordsProcessor::customOff (int id, juce::MidiBuffer& out, int pos, juce::int64 time)
{
    for (auto& h : customHeld)
    {
        if (! h.active || h.id != id) continue;
        for (int i = 0; i < h.count; ++i)
        {
            const int note = h.notes[(size_t) i];
            bool wasPending = false;
            for (auto it = pending.begin(); it != pending.end();)
            {
                if (it->sourceNote == 1000 + id && it->msg.getNoteNumber() == note) { wasPending = true; it = pending.erase (it); }
                else ++it;
            }
            auto& rc = refCount[1][(size_t) note];
            rc = juce::jmax (0, rc - 1);
            if (rc == 0 && ! wasPending)
                out.addEvent (juce::MidiMessage::noteOff (1, note), pos);
        }
        h = CustomHeld {};
        if (recording.load())
        {
            CaptureEvent e;
            e.on = false; e.inputNote = 1000 + id; e.seconds = (double) time / sr;
            pushCapture (e);
        }
    }
}

void NoviChordsProcessor::runCustom (juce::MidiBuffer& out, int numSamples)
{
    // incoming presses / releases / repeat requests
    auto scope = customFifo.read (customFifo.getNumReady());
    auto handle = [&] (int start, int size) {
        for (int i = 0; i < size; ++i)
        {
            const auto& ev = customBuf[(size_t) (start + i)];
            if (ev.type == 0) customOn (ev, out, 0, sampleClock);
            else if (ev.type == 1) customOff (ev.id, out, 0, sampleClock);
            else
            {
                // repeat hits: spread over one beat at the host tempo
                const double beatSamples = 60.0 / hostBpm.load() * sr;
                const double hitLen = beatSamples / (double) ev.hits;
                const float human = pHumanize->load() / 100.0f;
                for (int k = 0; k < ev.hits; ++k)
                {
                    Scheduled on;
                    on.time = sampleClock + (juce::int64) std::llround (hitLen * k);
                    on.serial = ++hitSerial;
                    on.name = ev.name;
                    std::vector<int> ns;
                    if (ev.mode == 1)      ns.push_back (ev.notes[(size_t) (arpIndex++ % ev.count)]);   // arpeggio: next note
                    else if (ev.mode == 2) ns.push_back (ev.notes[0] - (ev.notes[0] >= 36 ? 12 : 0));   // bass: lowest note, an octave down
                    else                   ns.assign (ev.notes.begin(), ev.notes.begin() + ev.count);  // chord / strum
                    on.count = (int) ns.size();
                    for (int n = 0; n < on.count; ++n)
                    {
                        on.notes[(size_t) n] = ns[(size_t) n];
                        const float jitter = 1.0f + human * (rng.nextFloat() * 2.0f - 1.0f);
                        on.vels[(size_t) n] = juce::jlimit (1, 127, juce::roundToInt (100.0f * jitter));
                    }
                    if (ev.mode == 3)
                    {
                        // strum: stagger each note as its own scheduled hit, all released together
                        const double gap = juce::jmax (0.012 * sr, pStrum->load() / 1000.0 * sr);
                        for (int n = 0; n < on.count; ++n)
                        {
                            Scheduled one = on;
                            one.count = 1; one.notes[0] = on.notes[(size_t) n]; one.vels[0] = on.vels[(size_t) n];
                            one.time = on.time + (juce::int64) std::llround (gap * n);
                            one.serial = n == 0 ? on.serial : ++hitSerial;
                            scheduled.push_back (one);
                            Scheduled off = one; off.on = false;
                            off.time = on.time + (juce::int64) std::llround (hitLen * 0.92);
                            scheduled.push_back (off);
                        }
                        continue;
                    }
                    scheduled.push_back (on);
                    Scheduled off = on; off.on = false;
                    off.time = on.time + (juce::int64) std::llround (hitLen * 0.92);
                    scheduled.push_back (off);
                }
            }
        }
    };
    handle (scope.startIndex1, scope.blockSize1);
    handle (scope.startIndex2, scope.blockSize2);

    // due scheduled hits
    const juce::int64 blockEnd = sampleClock + numSamples;
    std::stable_sort (scheduled.begin(), scheduled.end(), [] (const Scheduled& a, const Scheduled& b) { return a.time < b.time; });
    while (! scheduled.empty() && scheduled.front().time < blockEnd)
    {
        const auto s = scheduled.front();
        scheduled.erase (scheduled.begin());
        const int pos = (int) juce::jlimit<juce::int64> (0, numSamples - 1, s.time - sampleClock);
        for (int n = 0; n < s.count; ++n)
        {
            const int note = s.notes[(size_t) n];
            auto& rc = refCount[1][(size_t) note];
            if (s.on)
            {
                if (rc++ > 0) out.addEvent (juce::MidiMessage::noteOff (1, note), pos);
                out.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) s.vels[(size_t) n]), pos);
            }
            else
            {
                rc = juce::jmax (0, rc - 1);
                if (rc == 0) out.addEvent (juce::MidiMessage::noteOff (1, note), pos);
            }
        }
        if (recording.load())
        {
            CaptureEvent e;
            e.on = s.on; e.inputNote = 5000 + (s.serial % 100000); e.custom = true; e.name = s.name;
            e.count = s.count; e.notes = s.notes; e.vels = s.vels; e.velocity = 100; e.seconds = (double) s.time / sr;
            pushCapture (e);
        }
    }
}

//==============================================================================
// Producer recipes
void NoviChordsProcessor::loadRecipe (int recipe, int second)
{
    activeRecipeA.store (recipe);
    activeRecipeB.store (second);
}

void NoviChordsProcessor::clearRecipe()
{
    activeRecipeA.store (-1);
    activeRecipeB.store (-1);
    lastSection.clear();
}

std::vector<int> NoviChordsProcessor::recipeStepsA() const { return recipeLayout (activeRecipeA.load(), activeRecipeB.load()).stepsA; }
std::vector<int> NoviChordsProcessor::recipeStepsB() const { return recipeLayout (activeRecipeA.load(), activeRecipeB.load()).stepsB; }

void NoviChordsProcessor::setTakeFromSteps (const std::vector<int>& slots, const std::vector<double>& beats)
{
    nameEngine.update (currentSettings());
    const int centre = juce::jlimit (36, 96, 60 + 12 * juce::roundToInt (pOctave->load()));

    std::vector<CapturedChord> chords;
    double t = 0.0;
    for (size_t i = 0; i < slots.size(); ++i)
    {
        const int slot = slots[i];
        CapturedChord c;
        c.name  = juce::String::fromUTF8 (nameEngine.chordName (slot).c_str());
        c.roman = juce::String::fromUTF8 (nameEngine.roman (slot).c_str());
        auto notes = nameEngine.voice (slot, centre, {}, false).all();
        std::sort (notes.begin(), notes.end());
        c.notes = notes;
        c.velocity = 96;
        const double strumBeats = pStrum->load() / 1000.0 * hostBpm.load() / 60.0;
        const float human = pHumanize->load() / 100.0f;
        for (size_t k = 0; k < notes.size(); ++k)
        {
            const float jitter = 1.0f + human * (sectionRng.nextFloat() * 2.0f - 1.0f);   // message thread
            c.velocities.push_back (juce::jlimit (1, 127, juce::roundToInt (96.0f * jitter)));
            c.offsets.push_back (strumBeats * (double) k);
        }
        c.start = t;
        t += i < beats.size() ? beats[i] : 4.0;
        c.end = t;
        c.inputNote = 60 + slot;
        chords.push_back (std::move (c));
    }

    recording.store (false);
    {
        const juce::ScopedLock sl (takeLock);
        take = std::move (chords);
        takeBpm = hostBpm.load();
        takeStartSeconds = -1.0;
    }
    takeVersion.fetch_add (1);
}

static void repeatToFill (const std::vector<int>& steps, double beatsEach, double minBeats,
                          std::vector<int>& outSlots, std::vector<double>& outBeats)
{
    if (steps.empty()) return;
    double total = 0.0;
    do
    {
        for (int s : steps) { outSlots.push_back (s); outBeats.push_back (beatsEach); total += beatsEach; }
    } while (total < minBeats - 0.001);
}

void NoviChordsProcessor::recipeToMidi (int recipe)
{
    if (recipe < 0 || recipe >= (int) recipes().size()) return;
    loadRecipe (recipe);
    std::vector<int> slots; std::vector<double> beats;
    repeatToFill (recipeLayout (recipe, -1).stepsA, recipes()[(size_t) recipe].beats, 16.0, slots, beats);
    setTakeFromSteps (slots, beats);
}

juce::String NoviChordsProcessor::writeSection (RecipeFamily family)
{
    const auto& list = recipes();
    std::vector<int> verses, bridges;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        if (list[(size_t) i].family != family) continue;
        if (list[(size_t) i].verse)  verses.push_back (i);
        if (list[(size_t) i].bridge) bridges.push_back (i);
    }
    if (verses.empty() || bridges.empty()) return {};

    int v = -1, b = -1;
    for (int attempt = 0; attempt < 40; ++attempt)
    {
        v = verses[(size_t) sectionRng.nextInt ((int) verses.size())];
        b = bridges[(size_t) sectionRng.nextInt ((int) bridges.size())];
        const bool fresh = (v != lastVerse || verses.size() == 1) && (b != lastBridge || bridges.size() == 1);
        if (fresh && recipeLayout (v, b).unique.size() <= 12) break;
    }
    lastVerse = v; lastBridge = b;
    loadRecipe (v, b);

    const auto lay = recipeLayout (v, b);
    const auto& rv = list[(size_t) v];
    const auto& rb = list[(size_t) b];
    // Verses stay, bridges travel: 8 bars of verse, 4 bars of bridge, 4 bars of verse.
    const double vBeats = juce::jmin (rv.beats, 8.0), bBeats = juce::jmin (rb.beats, 4.0);
    std::vector<int> slots; std::vector<double> beats;
    repeatToFill (lay.stepsA, vBeats, 32.0, slots, beats);
    repeatToFill (lay.stepsB, bBeats, 16.0, slots, beats);
    repeatToFill (lay.stepsA, vBeats, 16.0, slots, beats);

    setTakeFromSteps (slots, beats);
    playSteps (1000, slots, beats, false);

    double total = 0.0; for (double x : beats) total += x;
    lastSection = juce::String::fromUTF8 (rv.name.c_str()) + juce::String::fromUTF8 (" → ") + juce::String::fromUTF8 (rb.name.c_str())
                + juce::String::fromUTF8 (" → verse · ") + juce::String (juce::roundToInt (total / 4.0)) + " bars";
    return lastSection;
}

void NoviChordsProcessor::stopProgression()
{
    seqStopReq.store (true);
}

void NoviChordsProcessor::runSequencer (juce::MidiBuffer& out, int numSamples)
{
    if (seqStopReq.exchange (false))
    {
        if (seqNote >= 0) noteOff (seqNote, out, 0, sampleClock);
        seqNote = -1;
        seqActive = false;
        seqRow.store (-1);
        seqStep.store (-1);
    }

    if (seqStartReq.exchange (false))
    {
        if (seqNote >= 0) noteOff (seqNote, out, 0, sampleClock);
        seqNote = -1;
        {
            const juce::SpinLock::ScopedLockType sl (seqLock);
            seqSlots = seqReqSlots;
            seqCount = seqReqCount;
            seqBeats = seqReqBeats;
            seqLoopNow = seqReqLoop;
        }
        seqActive = seqCount > 0;
        seqIndex = -1;
        seqNext = sampleClock;
    }

    const juce::int64 blockEnd = sampleClock + numSamples;
    while (seqActive && seqNext < blockEnd)
    {
        const int pos = (int) juce::jlimit<juce::int64> (0, numSamples - 1, seqNext - sampleClock);
        if (seqNote >= 0) { noteOff (seqNote, out, pos, seqNext); seqNote = -1; }

        if (++seqIndex >= seqCount)
        {
            if (seqLoopNow) seqIndex = 0;
            else
            {
                seqActive = false;
                seqRow.store (-1);
                seqStep.store (-1);
                break;
            }
        }

        seqNote = 60 + seqSlots[(size_t) seqIndex];     // home octave, so the Octave control applies
        noteOn (seqNote, 100, 1, seqNext, out, pos);
        seqStep.store (seqIndex);
        seqNext += (juce::int64) std::llround (seqBeats[(size_t) seqIndex] * 60.0 / hostBpm.load() * sr);
    }
}

void NoviChordsProcessor::auditionSlot (int slot, bool on)
{
    const juce::SpinLock::ScopedLockType lock (auditionWriteLock);
    auto scope = auditionFifo.write (1);
    if (scope.blockSize1 > 0) auditionBuf[(size_t) scope.startIndex1] = on ? slot + 1 : -(slot + 1);
    else if (scope.blockSize2 > 0) auditionBuf[(size_t) scope.startIndex2] = on ? slot + 1 : -(slot + 1);
}

//==============================================================================
void NoviChordsProcessor::pushCapture (const CaptureEvent& e)
{
    if (! recording.load())
        return;
    auto scope = captureFifo.write (1);
    if (scope.blockSize1 > 0) captureBuf[(size_t) scope.startIndex1] = e;
    else if (scope.blockSize2 > 0) captureBuf[(size_t) scope.startIndex2] = e;
}

void NoviChordsProcessor::noteOn (int n, int velocity, int channel, juce::int64 time, juce::MidiBuffer& out, int pos)
{
    if (held[(size_t) n].active)
        noteOff (n, out, pos, time);

    const auto s = currentSettings();
    if (s != engine.settings())
        engine.update (s);

    const int slot = n % 12;
    const int octShift = juce::jlimit (-2, 2, n / 12 - 5);   // MIDI 60-71 = home octave
    const int centre = juce::jlimit (36, 96, 60 + 12 * (juce::roundToInt (pOctave->load()) + octShift));
    const bool voiceLead = pVoiceLead->load() > 0.5f;

    std::vector<int> prev;
    if (voiceLead)
    {
        prev = lastUpper;   // shift the previous right hand into the new register
        for (auto& x : prev) x += centre - lastCentre;
    }

    const auto voiced = engine.voice (slot, centre, prev, voiceLead);
    lastUpper = voiced.upper;
    lastCentre = centre;

    auto notes = voiced.all();
    std::sort (notes.begin(), notes.end());

    const double strumSamples = pStrum->load() / 1000.0 * sr;
    const float human = pHumanize->load() / 100.0f;
    channel = juce::jlimit (1, 16, channel);

    std::array<int, 16> capVels {};
    std::array<double, 16> capDelays {};

    auto& h = held[(size_t) n];
    h.active = true;
    h.channel = channel;
    h.count = 0;

    for (size_t i = 0; i < notes.size() && h.count < (int) h.notes.size(); ++i)
    {
        const int note = notes[i];
        const float jitter = 1.0f + human * (rng.nextFloat() * 2.0f - 1.0f);
        const int vel = juce::jlimit (1, 127, juce::roundToInt ((float) velocity * jitter));

        capVels[(size_t) h.count] = vel;
        capDelays[(size_t) h.count] = strumSamples * (double) i / sr;
        h.notes[(size_t) h.count++] = note;

        // If another held chord is already sounding this note, re-strike it so every
        // chord gets a full, consistent attack (no silently "skipped" notes).
        if (refCount[(size_t) channel][(size_t) note]++ > 0)
            out.addEvent (juce::MidiMessage::noteOff (channel, note), pos);

        auto msg = juce::MidiMessage::noteOn (channel, note, (juce::uint8) vel);
        const auto delay = (juce::int64) std::llround (strumSamples * (double) i);
        if (delay == 0)
            out.addEvent (msg, pos);
        else
            pending.push_back ({ time + delay, msg, n });
    }

    lastSlot.store (slot);
    const int c = juce::jmin ((int) notes.size(), (int) lastNotes.size());
    for (int i = 0; i < c; ++i) lastNotes[(size_t) i].store (notes[(size_t) i]);
    lastNoteCount.store (c);
    playCounter.fetch_add (1);

    if (recording.load())
    {
        CaptureEvent e;
        e.on = true; e.inputNote = n; e.slot = slot; e.velocity = velocity; e.settings = s;
        e.count = h.count; e.notes = h.notes; e.vels = capVels; e.delaySec = capDelays; e.seconds = (double) time / sr;
        pushCapture (e);
    }
}

void NoviChordsProcessor::noteOff (int n, juce::MidiBuffer& out, int pos, juce::int64 time)
{
    auto& h = held[(size_t) n];
    if (! h.active)
        return;

    for (int i = 0; i < h.count; ++i)
    {
        const int note = h.notes[(size_t) i];

        bool wasPending = false;
        for (auto it = pending.begin(); it != pending.end();)
        {
            if (it->sourceNote == n && it->msg.getNoteNumber() == note) { wasPending = true; it = pending.erase (it); }
            else ++it;
        }

        auto& rc = refCount[(size_t) h.channel][(size_t) note];
        rc = juce::jmax (0, rc - 1);

        if (rc == 0)
        {
            if (! wasPending)
                out.addEvent (juce::MidiMessage::noteOff (h.channel, note), pos);
        }
        else if (wasPending)
        {
            out.addEvent (juce::MidiMessage::noteOn (h.channel, note, (juce::uint8) 100), pos);   // another chord still wants it
        }
    }

    if (recording.load())
    {
        CaptureEvent e;
        e.on = false; e.inputNote = n; e.seconds = (double) time / sr;
        pushCapture (e);
    }

    h = Held {};
}

void NoviChordsProcessor::allOff (juce::MidiBuffer& out, int pos)
{
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n].active)
            noteOff (n, out, pos, sampleClock + pos);
    pending.clear();
    auditionHeld.fill (false);
}

void NoviChordsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();   // NoviChords makes no sound itself — it drives your instrument over MIDI

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 20.0 && *bpm < 400.0)
                    hostBpm.store (*bpm);

    const int numSamples = buffer.getNumSamples();
    juce::MidiBuffer out;

    // Chords clicked in the UI
    {
        auto scope = auditionFifo.read (auditionFifo.getNumReady());
        auto handle = [&] (int start, int size) {
            for (int i = 0; i < size; ++i)
            {
                const int v = auditionBuf[(size_t) (start + i)];
                const int slot = std::abs (v) - 1;
                const int note = 60 + slot;
                if (v > 0) { auditionHeld[(size_t) slot] = true; noteOn (note, 100, 1, sampleClock, out, 0); }
                else if (auditionHeld[(size_t) slot]) { auditionHeld[(size_t) slot] = false; noteOff (note, out, 0, sampleClock); }
            }
        };
        handle (scope.startIndex1, scope.blockSize1);
        handle (scope.startIndex2, scope.blockSize2);
    }

    runSequencer (out, numSamples);
    runCustom (out, numSamples);

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int pos = meta.samplePosition;

        if (msg.isNoteOn())
            noteOn (msg.getNoteNumber(), msg.getVelocity(), msg.getChannel(), sampleClock + pos, out, pos);
        else if (msg.isNoteOff())
            noteOff (msg.getNoteNumber(), out, pos, sampleClock + pos);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            allOff (out, pos);
            out.addEvent (msg, pos);
        }
        else if (msg.isPitchWheel())
            continue;                  // FL Studio mangles pitch bend from VST3 MIDI out — bend on the instrument
        else
            out.addEvent (msg, pos);   // sustain pedal, mod wheel, other CCs pass straight through
    }

    // Strummed notes that fall inside this block
    const juce::int64 blockEnd = sampleClock + numSamples;
    for (auto it = pending.begin(); it != pending.end();)
    {
        if (it->time < blockEnd)
        {
            out.addEvent (it->msg, (int) juce::jlimit<juce::int64> (0, numSamples - 1, it->time - sampleClock));
            it = pending.erase (it);
        }
        else ++it;
    }

    midi.swapWith (out);
    sampleClock = blockEnd;
}

//==============================================================================
// Recorder (message thread)
void NoviChordsProcessor::startRecording()
{
    {
        const juce::ScopedLock sl (takeLock);
        take.clear();
        takeStartSeconds = -1.0;
        takeBpm = hostBpm.load();
    }
    captureFifo.reset();
    recording.store (true);
    takeVersion.fetch_add (1);
}

void NoviChordsProcessor::stopRecording()
{
    recording.store (false);
    timerCallback();   // drain what is left

    const juce::ScopedLock sl (takeLock);
    // Close chords that were still held when recording stopped
    double last = 0.0;
    for (auto& c : take) last = juce::jmax (last, c.start, c.end);
    for (auto& c : take)
        if (c.end < 0.0) c.end = juce::jmax (c.start + 0.25, last);
    takeVersion.fetch_add (1);
}

void NoviChordsProcessor::clearRecording()
{
    recording.store (false);
    captureFifo.reset();
    const juce::ScopedLock sl (takeLock);
    take.clear();
    takeStartSeconds = -1.0;
    takeVersion.fetch_add (1);
}

std::vector<CapturedChord> NoviChordsProcessor::getTake() const
{
    const juce::ScopedLock sl (takeLock);
    return take;
}

void NoviChordsProcessor::timerCallback()
{
    const int ready = captureFifo.getNumReady();
    if (ready == 0)
        return;

    auto scope = captureFifo.read (ready);
    const juce::ScopedLock sl (takeLock);

    auto handle = [&] (int start, int size) {
        for (int i = 0; i < size; ++i)
        {
            const auto& e = captureBuf[(size_t) (start + i)];
            if (takeStartSeconds < 0.0)
            {
                if (! e.on) continue;          // ignore releases of keys held before recording
                takeStartSeconds = e.seconds;
                takeBpm = hostBpm.load();
            }
            const double beat = (e.seconds - takeStartSeconds) * takeBpm / 60.0;

            if (e.on)
            {
                CapturedChord c;
                if (e.custom)
                {
                    c.name = juce::String::fromUTF8 (e.name.data());
                }
                else
                {
                    if (e.settings != nameEngine.settings())
                        nameEngine.update (e.settings);
                    c.name = juce::String::fromUTF8 (nameEngine.chordName (e.slot).c_str());
                    c.roman = juce::String::fromUTF8 (nameEngine.roman (e.slot).c_str());
                }
                c.notes.assign (e.notes.begin(), e.notes.begin() + e.count);
                c.velocities.assign (e.vels.begin(), e.vels.begin() + e.count);
                for (int k = 0; k < e.count; ++k)
                    c.offsets.push_back (e.delaySec[(size_t) k] * takeBpm / 60.0);
                c.velocity = e.velocity;
                c.start = beat;
                c.inputNote = e.inputNote;
                take.push_back (std::move (c));
            }
            else
            {
                for (auto it = take.rbegin(); it != take.rend(); ++it)
                    if (it->inputNote == e.inputNote && it->end < 0.0) { it->end = juce::jmax (it->start + 0.05, beat); break; }
            }
        }
    };
    handle (scope.startIndex1, scope.blockSize1);
    handle (scope.startIndex2, scope.blockSize2);
    takeVersion.fetch_add (1);
}

const juce::StringArray& NoviChordsProcessor::quantizeNames()
{
    static const juce::StringArray names { "No snap", "Snap 1/16", "Snap 1/8", "Snap 1/4", "Snap 1/2", "Snap 1 bar" };
    return names;
}

static double quantizeGrid (int index)
{
    static const double grid[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0 };
    return grid[juce::jlimit (0, 5, index)];
}

juce::File NoviChordsProcessor::writeTakeToMidiFile (const juce::File& file, int qIndex) const
{
    const auto chords = getTake();
    if (chords.empty())
        return {};

    constexpr int ppq = 960;
    const double grid = quantizeGrid (qIndex);
    auto snap = [grid] (double b) { return grid > 0.0 ? std::round (b / grid) * grid : b; };

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / takeBpm)), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "NoviChords"), 0.0);

    double lastEnd = 0.0;
    for (const auto& c : chords)
    {
        double start = snap (c.start);
        double end = c.end < 0.0 ? c.start + 1.0 : c.end;
        end = snap (end);
        if (end <= start) end = start + (grid > 0.0 ? grid : 0.25);
        lastEnd = juce::jmax (lastEnd, end);

        for (size_t k = 0; k < c.notes.size(); ++k)
        {
            // Strum: each note keeps its own delay after the (snapped) chord start.
            const double on = start + (k < c.offsets.size() ? c.offsets[k] : 0.0);
            if (on >= end - 0.01)
                continue;   // released before the strum reached this note, so it never sounded
            // Humanize: each note keeps its own velocity.
            const int vel = k < c.velocities.size() ? c.velocities[k] : c.velocity;
            seq.addEvent (juce::MidiMessage::noteOn (1, c.notes[k], (juce::uint8) juce::jlimit (1, 127, vel)), on * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (1, c.notes[k]), end * ppq);
        }
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), lastEnd * ppq);
    seq.updateMatchedPairs();
    seq.sort();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (seq);

    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (! os.openedOk() || ! mf.writeTo (os))
        return {};
    os.flush();
    return file;
}

juce::File NoviChordsProcessor::writeTakeToTempMidi (int qIndex) const
{
    const auto chords = getTake();
    juce::String label = "NoviChords";
    for (size_t i = 0; i < chords.size() && i < 4; ++i)
        label << " " << chords[i].name;
    label = juce::File::createLegalFileName (label.replace (juce::String::fromUTF8 ("♯"), "#")
                                                  .replace (juce::String::fromUTF8 ("♭"), "b")
                                                  .replace (juce::String::fromUTF8 ("°"), "dim")
                                                  .replace (juce::String::fromUTF8 ("ø"), "hd")
                                                  .replace ("/", "-"));
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("NoviChords");
    return writeTakeToMidiFile (dir.getChildFile (label + ".mid"), qIndex);
}

//==============================================================================
juce::AudioProcessorEditor* NoviChordsProcessor::createEditor()
{
    return new NoviChordsEditor (*this);
}

void NoviChordsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("quantize", quantizeIndex, nullptr);
    state.setProperty ("mapView", mapView, nullptr);
    state.setProperty ("sigLength", sigLengthIndex, nullptr);
    state.setProperty ("sigLoop", sigLoop, nullptr);
    state.setProperty ("sigSource", sigSource, nullptr);
    state.setProperty ("editorPage", editorPage, nullptr);
    state.setProperty ("repeatMode", repeatMode, nullptr);
    state.setProperty ("recipeA", activeRecipeA.load(), nullptr);
    state.setProperty ("recipeB", activeRecipeB.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void NoviChordsProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            quantizeIndex = (int) tree.getProperty ("quantize", 2);
            mapView = juce::jlimit (0, 2, (int) tree.getProperty ("mapView", 0));
            sigLengthIndex = juce::jlimit (0, 2, (int) tree.getProperty ("sigLength", 1));
            sigLoop = (bool) tree.getProperty ("sigLoop", false);
            sigSource = juce::jlimit (0, 2, (int) tree.getProperty ("sigSource", 0));
            editorPage = juce::jlimit (0, 1, (int) tree.getProperty ("editorPage", 0));
            repeatMode = juce::jlimit (0, 3, (int) tree.getProperty ("repeatMode", 0));
            activeRecipeA.store (juce::jlimit (-1, (int) neo::recipes().size() - 1, (int) tree.getProperty ("recipeA", -1)));
            activeRecipeB.store (juce::jlimit (-1, (int) neo::recipes().size() - 1, (int) tree.getProperty ("recipeB", -1)));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NoviChordsProcessor();
}
