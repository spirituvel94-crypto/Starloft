#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

static const StringArray scaleNames { "Phrygian","Phrygian dominant","Dorian","Lydian","Minor","Major","Mixolydian","Locrian","Harmonic minor","Melodic minor","Hungarian minor","Double harmonic","Hirajoshi","Whole tone" };
static const std::vector<std::vector<int>> scales { {0,1,3,5,7,8,10},{0,1,4,5,7,8,10},{0,2,3,5,7,9,10},{0,2,4,6,7,9,11},{0,2,3,5,7,8,10},{0,2,4,5,7,9,11},{0,2,4,5,7,9,10},{0,1,3,5,6,8,10},{0,2,3,5,7,8,11},{0,2,3,5,7,9,11},{0,2,3,6,7,8,11},{0,1,4,5,7,8,11},{0,2,3,7,8},{0,2,4,6,8,10} };
struct Sound { const char* name; int wave; float ratio, fm, att, tail, detune; }; // wave: 0 sine 1 saw 2 square 3 triangle
static const Sound sounds[] = { {"Glass",0,3.5f,2,.002f,.3f,0},{"Jet",1,0,0,.005f,.15f,18},{"Pluck",2,0,0,.002f,.07f,4},{"Bell",0,7,1.2f,.002f,.7f,0},{"Silk",3,0,0,.04f,.45f,9},{"Acid",1,1,.6f,.002f,.12f,0},{"Crystal",0,2,3,.002f,.2f,3},{"Vapor",3,.5f,1,.08f,.6f,25},{"Laser",2,1.5f,2.5f,.001f,.09f,0},{"Halo",0,1,.8f,.02f,.9f,12} };
static const char* shapes[] = { "Ascent","Spiral","Leapfrog","Tidal","Comet" };
static const char* rhythms[] = { "xxxxxxxxxxxxxxxx","x.xxx.xxx.xxx.xx","xx.xx.xx.xx.xx.x","x..x..x.x..x..x.","x.x.xx.x.x.xx.x." };
static const char* ids[] = { "tempo","rate","gate","lfor","lfod","inten","depth","prism","chaos","shut","retr","rand","vol" };
struct Voice { bool live = false; int age = 0, att = 1, len = 1, wave = 0; double p1 = 0, p2 = 0, pm = 0; float f = 0, ratio = 0, fm = 0, det = 0, gain = 0, pan = 0; };

class Starloft : public AudioProcessor
{
public:
    AudioProcessorValueTreeState state;
    std::atomic<int> shown { 0 }, bar { 0 }, fly { 0 };
    Starloft() : AudioProcessor (BusesProperties().withOutput ("Out", AudioChannelSet::stereo(), true)), state (*this, nullptr, "STATE", layout()) {}

    static AudioProcessorValueTreeState::ParameterLayout layout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        const char* n[] = { "Tempo","Rate","Gate","LFO Rate","LFO Depth","Intensity","Depth","Prism","Chaos","Shutter","Retrigger","Randomizer","Volume" };
        const float r[13][3] = { {120,210,148},{0,2,1},{.2f,3,1},{.05f,8,.3f},{0,1,.4f},{0,1,.5f},{0,1,.5f},{0,1,.35f},{0,1,.1f},{0,1,0},{0,1,.1f},{0,99,0},{0,1,.7f} };
        for (int i = 0; i < 13; ++i)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids[i], 1 }, n[i], NormalisableRange<float> (r[i][0], r[i][1], (i == 1 || i == 11) ? 1.0f : 0.0f), r[i][2]));
        StringArray presets; for (int i = 0; i < 50; ++i) presets.add (String (i + 1) + ". " + sounds[i % 10].name + " " + shapes[i / 10]);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "preset", 1 }, "Preset", presets, 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 0));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { "trans", 1 }, "Transpose", -12, 12, 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "play", 1 }, "Play", false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "DAW Sync", false));
        return l;
    }
    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }
    void set (const char* id, float v) { auto* p = state.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); }

    void loadPreset (int i)
    {
        set ("preset", (float) i); set ("scale", (float) ((i * 3 + i / 10) % 14));
        set ("tempo", (float) (132 + (i * 17) % 56)); set ("rate", i % 7 == 4 ? 0.0f : 1.0f);
    }
    void newMelody() { set ("rand", (float) (((int) get ("rand") + 1 + Random::getSystemRandom().nextInt (98)) % 100)); }
    void surprise()
    {
        auto& r = Random::getSystemRandom();
        fly = 1; loadPreset (r.nextInt (50)); newMelody();
        const int flying[] = { 3, 1, 2, 12 };
        set ("scale", (float) flying[r.nextInt (4)]); set ("depth", .8f); set ("prism", .7f); set ("lfod", .7f);
        set ("lfor", .12f); set ("gate", 1.8f); set ("chaos", .15f + .25f * r.nextFloat()); set ("play", 1);
    }

    void compose (int pre, int seed, int scale)
    {
        Random r (pre * 977 + seed * 131 + 17);
        const int sh = pre / 10, len = (int) scales[(size_t) scale].size();
        int motif[8], prog[4] = { 0, 0, 0, 0 };
        for (auto& m : motif) m = r.nextInt (7);
        for (int i = 1; i < 4; ++i) prog[i] = r.nextInt (len);
        const int lifts[] = { 0, 0, 2, 4, 7, 4, 9, 2 };
        for (int b = 0; b < 32; ++b)
        {
            const int sec = b / 4, root = prog[(b + (sec > 3 ? sec : 0)) % 4];
            if (b % 8 == 0) motif[r.nextInt (8)] = r.nextInt (9);
            for (int i = 0; i < 16; ++i)
            {
                const int m = motif[i % 8];
                const int shape[] = { (i % 8) * 2 + m % 2, roundToInt (5 + 5 * std::sin ((float) (b * 16 + i) * .45f)) + m % 3,
                    (i * 3) % 7 + (i % 2) * len, std::abs ((i + b * 3) % 14 - 7) + m % 2 * 2, i < 8 ? m + i : len * 2 - i + m };
                deg[b * 16 + i] = root + shape[sh] + lifts[sec];
                hit[b * 16 + i] = rhythms[(pre % 10 + sh + sec % 2) % 5][i] == 'x' && ! (b % 8 == 7 && i > 11 && r.nextBool());
            }
        }
    }

    void prepareToPlay (double rate, int) override
    {
        sr = rate; echo.setSize (2, (int) (sr * 2)); echo.clear(); reverb.setSampleRate (sr); reverb.reset();
        for (auto& v : voices) v.live = false;
        pos = step = write = 0; low[0] = low[1] = band[0] = band[1] = 0; key = -1;
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override { return b.getMainOutputChannelSet() == AudioChannelSet::stereo(); }

    void note (float f, float seconds, float pan, float gain, int delay)
    {
        const auto& s = sounds[(int) get ("preset") % 10];
        auto& v = voices[next++ % voices.size()];
        v = Voice(); v.live = true; v.f = f; v.wave = s.wave; v.ratio = s.ratio; v.fm = s.fm * (.3f + get ("inten"));
        v.det = std::pow (2.0f, s.detune / 1200.0f) - 1; v.pan = pan; v.gain = gain; v.age = -delay;
        v.att = jmax (1, (int) (s.att * sr)); v.len = v.att + (int) ((seconds + s.tail * get ("gate")) * sr);
    }
    static float osc (int w, double p)
    {
        if (w == 0) return std::sin ((float) (p * MathConstants<double>::twoPi));
        if (w == 1) return (float) (2 * p - 1) * .6f;
        if (w == 2) return p < .5 ? .5f : -.5f;
        return (float) (4 * std::abs (p - .5) - 1);
    }

    void processBlock (AudioBuffer<float>& buf, MidiBuffer& midi) override
    {
        ScopedNoDenormals nd; buf.clear();
        for (const auto m : midi)
            if (m.getMessage().isNoteOn()) set ("trans", (float) jlimit (-12, 12, m.getMessage().getNoteNumber() - 57));
        const int pre = (int) get ("preset"), seed = (int) get ("rand"), sc = (int) get ("scale");
        if (const int k = pre + seed * 50 + sc * 5000; k != key) { compose (pre, seed, sc); key = k; }
        double bpm = get ("tempo"); bool play = get ("play") > .5f;
        if (get ("sync") > .5f)
            if (auto* h = getPlayHead())
                if (auto p = h->getPosition()) { if (auto b = p->getBpm()) bpm = *b; play = p->getIsPlaying(); }
        const float beat[] = { .5f, .25f, .125f };
        const int stepLen = (int) (sr * 60.0 / bpm * beat[(int) get ("rate")]);
        const float gate = get ("gate"), chaos = get ("chaos"), prism = get ("prism"), retr = get ("retr"), shut = get ("shut"),
                    inten = get ("inten"), depth = get ("depth"), vol = get ("vol"), lfor = get ("lfor"), lfod = get ("lfod"), trans = get ("trans");
        Reverb::Parameters rp; rp.roomSize = .5f + depth * .45f; rp.wetLevel = depth * .4f; rp.dryLevel = 1; reverb.setParameters (rp);
        const int delay = jlimit (1, echo.getNumSamples() - 1, (int) (sr * 45.0 / bpm));
        auto* L = buf.getWritePointer (0); auto* R = buf.getWritePointer (1);

        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            if (! play) { pos = step = 0; }
            else
            {
                if (pos >= stepLen) { pos = 0; ++step; }
                if (pos == 0)
                {
                    const int at = step % 512; bar = at / 16;
                    if (hit[at] || rnd.nextFloat() < chaos * .3f)
                    {
                        const auto& s = scales[(size_t) sc]; const int n = (int) s.size();
                        const int d = deg[at] + (rnd.nextFloat() < chaos * .5f ? rnd.nextInt (7) - 3 : 0);
                        const int oct = (int) std::floor ((float) d / (float) n);
                        const int up = (pre % 3 == 2 ? 1 : 0) + fly.load() + (rnd.nextFloat() < chaos * .2f ? 1 : 0);
                        const float f = 220.0f * std::pow (2.0f, ((float) (s[(size_t) (d - oct * n)] + 12 * (oct + up)) + trans) / 12.0f);
                        const float sec = (float) stepLen / (float) sr, pan = std::sin ((float) at * .2f) * .7f;
                        const int reps = rnd.nextFloat() < retr * .6f ? 3 : 1;
                        for (int k = 0; k < reps; ++k) note (f, sec * gate / (float) reps * .6f, pan, .16f, k * stepLen / reps);
                        if (prism > 0) { note (f * 1.5f, sec * gate * .6f, -pan, prism * .07f, 0); note (f * 2, sec * .4f, pan * -.5f, prism * .06f, stepLen / 2); }
                        shown = d;
                    }
                }
            }
            float x[2] = { 0, 0 };
            for (auto& v : voices)
            {
                if (! v.live || ++v.age < 0) continue;
                if (v.age >= v.len) { v.live = false; continue; }
                const float env = v.age < v.att ? (float) v.age / (float) v.att : std::pow (.001f, (float) (v.age - v.att) / (float) (v.len - v.att));
                const float mod = osc (0, v.pm) * v.fm * v.f * (1 - (float) v.age / (float) v.len);
                v.pm += v.f * v.ratio / sr; v.pm -= std::floor (v.pm);
                v.p1 += (v.f * (1 + v.det) + mod) / sr; v.p1 -= std::floor (v.p1);
                v.p2 += (v.f * (1 - v.det) + mod) / sr; v.p2 -= std::floor (v.p2);
                const float s = (osc (v.wave, v.p1) + osc (v.wave, v.p2)) * .5f * env * v.gain;
                x[0] += s * (1 - v.pan); x[1] += s * (1 + v.pan);
            }
            lfo += lfor / sr; lfo -= std::floor (lfo);
            const float cut = jlimit (80.0f, (float) sr / 7, (800 + inten * 8000) * (1 + osc (0, lfo) * lfod * .8f));
            const float c = 2 * std::sin (MathConstants<float>::pi * cut / (float) sr), damp = 1.2f - inten * .8f;
            const float target = (play && pos > stepLen / 2) ? 1 - shut : 1.0f;
            chop += .02f * (target - chop);
            for (int ch = 0; ch < 2; ++ch)
            {
                low[ch] += c * band[ch]; band[ch] += c * (x[ch] - low[ch] - damp * band[ch]);
                const float dry = low[ch] * chop;
                const float d = echo.getSample (ch, (write + echo.getNumSamples() - delay) % echo.getNumSamples());
                echo.setSample (ch, write, dry + d * (.25f + depth * .45f));
                (ch == 0 ? L : R)[i] = std::tanh ((dry + d * depth) * vol);
            }
            write = (write + 1) % echo.getNumSamples();
            if (play) ++pos;
        }
        reverb.processStereo (L, R, buf.getNumSamples());
    }

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Starloft"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock& d) override
    { auto t = state.copyState(); t.setProperty ("fly", fly.load(), nullptr); if (auto x = t.createXml()) copyXmlToBinary (*x, d); }
    void setStateInformation (const void* d, int n) override
    { if (auto x = getXmlFromBinary (d, n)) { auto t = ValueTree::fromXml (*x); state.replaceState (t); fly = (int) t.getProperty ("fly", 0); } }

private:
    std::array<Voice, 48> voices;
    AudioBuffer<float> echo;
    Reverb reverb;
    Random rnd;
    int deg[512] = {}; bool hit[512] = {};
    double sr = 44100, lfo = 0;
    float low[2] = {}, band[2] = {}, chop = 1;
    int pos = 0, step = 0, write = 0, key = -1;
    size_t next = 0;
};

struct Glow : LookAndFeel_V4
{
    Glow()
    {
        setColour (TextButton::buttonColourId, Colours::white);
        setColour (TextButton::buttonOnColourId, Colour (0xffff6a00));
        setColour (TextButton::textColourOffId, Colour (0xff4a1c00));
        setColour (TextButton::textColourOnId, Colours::white);
        setColour (ComboBox::backgroundColourId, Colours::white);
        setColour (ComboBox::textColourId, Colour (0xff4a1c00));
        setColour (ComboBox::arrowColourId, Colour (0xffff6a00));
        setColour (PopupMenu::backgroundColourId, Colours::white);
        setColour (PopupMenu::textColourId, Colour (0xff4a1c00));
        setColour (Label::textColourId, Colour (0xff4a1c00));
        setColour (Slider::textBoxTextColourId, Colour (0xff4a1c00));
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float t, float a, float b, Slider&) override
    {
        auto r = Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre (56, 56);
        for (int i = 4; i > 0; --i) { g.setColour (Colour (0xffff8a2b).withAlpha (.15f)); g.fillEllipse (r.expanded ((float) i * 2.5f)); }
        g.setColour (Colours::white); g.fillEllipse (r);
        g.setColour (Colour (0xffff6a00)); g.drawEllipse (r, 3);
        auto c = r.getCentre(); const float an = a + t * (b - a);
        g.drawLine (c.x, c.y, c.x + 23 * std::sin (an), c.y - 23 * std::cos (an), 4);
    }
};

class Editor : public AudioProcessorEditor, private Timer
{
public:
    explicit Editor (Starloft& s) : AudioProcessorEditor (s), au (s)
    {
        setLookAndFeel (&glow);
        for (int i = 0; i < 13; ++i)
        {
            knob[i].setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            knob[i].setTextBoxStyle (Slider::TextBoxBelow, false, 60, 16);
            addAndMakeVisible (knob[i]);
            knobAtt.add (new AudioProcessorValueTreeState::SliderAttachment (au.state, ids[i], knob[i]));
            label[i].setText (au.state.getParameter (ids[i])->getName (20), dontSendNotification);
            label[i].setJustificationType (Justification::centred); addAndMakeVisible (label[i]);
        }
        const char* bid[] = { "preset", "scale", "trans" };
        for (int i = 0; i < 3; ++i)
        {
            if (i < 2) box[i].addItemList (au.state.getParameter (bid[i])->getAllValueStrings(), 1);
            else for (int t = -12; t <= 12; ++t) box[i].addItem ("Transpose " + String (t), t + 13);
            addAndMakeVisible (box[i]);
            if (i > 0) boxAtt.add (new AudioProcessorValueTreeState::ComboBoxAttachment (au.state, bid[i], box[i]));
        }
        box[0].onChange = [this] { au.loadPreset (box[0].getSelectedItemIndex()); };
        const char* bn[] = { "TAKE OFF", "DAW SYNC", "NEW MELODY", "SURPRISE" };
        for (int i = 0; i < 4; ++i) { btn[i].setButtonText (bn[i]); addAndMakeVisible (btn[i]); }
        btn[0].setClickingTogglesState (true); btn[1].setClickingTogglesState (true);
        playAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (au.state, "play", btn[0]);
        syncAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (au.state, "sync", btn[1]);
        btn[2].onClick = [this] { au.newMelody(); };
        btn[3].onClick = [this] { au.surprise(); };
        for (auto& s2 : stars) s2 = { rnd.nextFloat() * 6.28f, rnd.nextFloat() };
        setSize (760, 640); startTimerHz (30);
    }
    ~Editor() override { setLookAndFeel (nullptr); }
    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xfffff8f1));
        const Rectangle<float> sky (20, 10, 720, 300);
        g.setGradientFill (ColourGradient (Colour (0xffff5500), 0, 10, Colour (0xffffc58a), 0, 310, false));
        g.fillRoundedRectangle (sky, 90);
        {
            Graphics::ScopedSaveState save (g); g.reduceClipRegion (sky.toNearestInt());
            g.setColour (Colours::white);
            for (auto& s : stars)
            {
                const float r = s.y * s.y * 420; const Point<float> d (std::cos (s.x), std::sin (s.x)), c (380, 150);
                g.drawLine (Line<float> (c + d * r, c + d * (r * 1.1f + 1)), s.y * 3);
            }
            for (size_t i = 0; i < trail.size(); ++i)
            {
                g.fillEllipse (trail[i].x - 5, trail[i].y - 5, 10, 10);
                if (i > 0) g.drawLine (Line<float> (trail[i - 1], trail[i]), 2);
            }
        }
        g.setColour (Colours::white); g.setFont (34.0f);
        g.drawText ("Starloft", 0, 20, 760, 40, Justification::centred);
        g.setFont (18.0f); g.drawText ("Bar " + String (au.bar + 1) + " of 32", 0, 280, 760, 22, Justification::centred);
    }
    void resized() override
    {
        for (int i = 0; i < 3; ++i) box[i].setBounds (20 + i * 244, 325, 232, 30);
        for (int i = 0; i < 4; ++i) btn[i].setBounds (20 + i * 183, 367, 171, 36);
        for (int i = 0; i < 13; ++i)
        {
            const int x = 20 + (i % 7) * 103, y = 415 + (i / 7) * 110;
            label[i].setBounds (x, y, 103, 18); knob[i].setBounds (x, y + 18, 103, 90);
        }
    }
private:
    void timerCallback() override
    {
        const bool on = au.get ("play") > .5f || au.get ("sync") > .5f;
        for (auto& s : stars) s.y = std::fmod (s.y + (on ? .012f : .002f), 1.0f);
        for (auto& p : trail) p.x -= 8;
        trail.erase (std::remove_if (trail.begin(), trail.end(), [] (Point<float> p) { return p.x < 20; }), trail.end());
        if (on) trail.push_back ({ 620.0f, jlimit (70.0f, 270.0f, 260.0f - (float) au.shown * 9) });
        box[0].setSelectedItemIndex ((int) au.get ("preset"), dontSendNotification);
        repaint();
    }
    Starloft& au;
    Glow glow;
    Slider knob[13];
    Label label[13];
    ComboBox box[3];
    TextButton btn[4];
    OwnedArray<AudioProcessorValueTreeState::SliderAttachment> knobAtt;
    OwnedArray<AudioProcessorValueTreeState::ComboBoxAttachment> boxAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> playAtt, syncAtt;
    Random rnd;
    std::array<Point<float>, 80> stars;
    std::vector<Point<float>> trail;
};

AudioProcessorEditor* Starloft::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Starloft(); }
