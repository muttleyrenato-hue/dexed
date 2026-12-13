#include "EnvelopeEditorComponent.h"
#include "../DXLookNFeel.h"
#include "parameter/Model.h"
#include <cmath>
using namespace juce;

static const Colour ENV_COLORS[6] = {
    Colour(0xff39ff14), Colour(0xffffb733), Colour(0xff00e5ff),
    Colour(0xffff4da6), Colour(0xffffe14d), Colour(0xffff6647)
};

static float EG_rate_rise_duration[128] = {
38.00000 ,34.96000 ,31.92000 ,28.88000 ,25.84000 ,
22.80000 ,20.64000 ,18.48000 ,16.32000 ,14.16000 ,
12.00000 ,11.10000 ,10.20000 ,9.30000 ,8.40000 ,
7.50000 ,6.96000 ,6.42000 ,5.88000 ,5.34000 ,
4.80000 ,4.38000 ,3.96000 ,3.54000 ,3.12000 ,
2.70000 ,2.52000 ,2.34000 ,2.16000 ,1.98000 ,
1.80000 ,1.70000 ,1.60000 ,1.50000 ,1.40000 ,
1.30000 ,1.22962 ,1.15925 ,1.08887 ,1.01850 ,
0.94813 ,0.87775 ,0.80737 ,0.73700 ,0.69633 ,
0.65567 ,0.61500 ,0.57833 ,0.54167 ,0.50500 ,
0.47300 ,0.44100 ,0.40900 ,0.37967 ,0.35033 ,
0.32100 ,0.28083 ,0.24067 ,0.20050 ,0.16033 ,
0.12017 ,0.08000 ,0.07583 ,0.07167 ,0.06750 ,
0.06333 ,0.05917 ,0.05500 ,0.04350 ,0.03200 ,
0.02933 ,0.02667 ,0.02400 ,0.02200 ,0.02000 ,
0.01800 ,0.01667 ,0.01533 ,0.01400 ,0.01300 ,
0.01200 ,0.01100 ,0.01000 ,0.00900 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00767 ,0.00733 ,
0.00700 ,0.00633 ,0.00567 ,0.00500 ,0.00433 ,
0.00367 ,0.00300 ,0.00300 ,0.00300 ,0.00300 ,
0.00300 ,0.00300 ,0.00300 ,0.00300 ,0.00300 ,
0.00300 ,0.00300 ,0.00300 ,0.00300 ,0.00300 ,
0.00300 ,0.00300 ,0.00300 ,0.00300 ,0.00300 ,
0.00300 ,0.00300 ,0.00300 ,0.00300 ,0.00300 ,
0.00300 ,0.00300 ,0.00300 ,0.00300 ,0.00300 ,
0.00300 ,0.00300 ,0.00300 };

static float EG_rate_decay_duration[128] = {
318.00000 ,283.75000 ,249.50000 ,215.25000 ,181.00000 ,
167.80000 ,154.60001 ,141.39999 ,128.20000 ,115.00000 ,
104.60000 ,94.20000 ,83.80000 ,73.40000 ,63.00000 ,
58.34000 ,53.68000 ,49.02000 ,44.36000 ,39.70000 ,
35.76000 ,31.82000 ,27.88000 ,23.94000 ,20.00000 ,
18.24000 ,16.48000 ,14.72000 ,12.96000 ,11.20000 ,
10.36000 ,9.52000 ,8.68000 ,7.84000 ,7.00000 ,
6.83250 ,6.66500 ,6.49750 ,6.33000 ,6.16250 ,
5.99500 ,5.82750 ,5.66000 ,5.10000 ,4.54000 ,
3.98000 ,3.64833 ,3.31667 ,2.98500 ,2.65333 ,
2.32167 ,1.99000 ,1.77333 ,1.55667 ,1.34000 ,
1.22333 ,1.10667 ,0.99000 ,0.89667 ,0.80333 ,
0.71000 ,0.65000 ,0.59000 ,0.53000 ,0.47000 ,
0.41000 ,0.32333 ,0.23667 ,0.15000 ,0.12700 ,
0.10400 ,0.08100 ,0.07667 ,0.07233 ,0.06800 ,
0.06100 ,0.05400 ,0.04700 ,0.04367 ,0.04033 ,
0.03700 ,0.03300 ,0.02900 ,0.02500 ,0.02333 ,
0.02167 ,0.02000 ,0.01767 ,0.01533 ,0.01300 ,
0.01133 ,0.00967 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800 ,0.00800 ,0.00800 ,
0.00800 ,0.00800 ,0.00800
};

static float EG_percent[128] = {
0.00001 ,0.00001 ,0.00001 ,0.00001 ,0.00001 ,
0.00001 ,0.00001 ,0.00001 ,0.00001 ,0.00001 ,
0.00001 ,0.00001 ,0.00001 ,0.00001 ,0.00001 ,
0.00001 ,0.00001 ,0.00001 ,0.00001 ,0.00001 ,
0.00001 ,0.00001 ,0.00001 ,0.00001 ,0.00001 ,
0.00001 ,0.00001 ,0.00001 ,0.00001 ,0.00001 ,
0.00001 ,0.00001 ,0.00501 ,0.01001 ,0.01500 ,
0.02000 ,0.02800 ,0.03600 ,0.04400 ,0.05200 ,
0.06000 ,0.06800 ,0.07600 ,0.08400 ,0.09200 ,
0.10000 ,0.10800 ,0.11600 ,0.12400 ,0.13200 ,
0.14000 ,0.15000 ,0.16000 ,0.17000 ,0.18000 ,
0.19000 ,0.20000 ,0.21000 ,0.22000 ,0.23000 ,
0.24000 ,0.25100 ,0.26200 ,0.27300 ,0.28400 ,
0.29500 ,0.30600 ,0.31700 ,0.32800 ,0.33900 ,
0.35000 ,0.36500 ,0.38000 ,0.39500 ,0.41000 ,
0.42500 ,0.44000 ,0.45500 ,0.47000 ,0.48500 ,
0.50000 ,0.52000 ,0.54000 ,0.56000 ,0.58000 ,
0.60000 ,0.62000 ,0.64000 ,0.66000 ,0.68000 ,
0.70000 ,0.73200 ,0.76400 ,0.79600 ,0.82800 ,
0.86000 ,0.89500 ,0.93000 ,0.96500 ,1.00000 ,
1.00000 ,1.00000 ,1.00000 ,1.00000 ,1.00000 ,
1.00000 ,1.00000 ,1.00000 ,1.00000 ,1.00000 ,
1.00000 ,1.00000 ,1.00000 ,1.00000 ,1.00000 ,
1.00000 ,1.00000 ,1.00000 ,1.00000 ,1.00000 ,
1.00000 ,1.00000 ,1.00000 ,1.00000 ,1.00000 ,
1.00000 ,1.00000 ,1.00000 };

static double getDuration(int rate, int ll, int lr) {
    float *dur = (lr > ll) ? EG_rate_rise_duration : EG_rate_decay_duration;
    return dur[rate] * fabs(EG_percent[lr] - EG_percent[ll]);
}

static void drawLedBg(Graphics& g, float w, float h) {
    ColourGradient gg(Colour(0xff07130d), 0, 0, Colour(0xff030805), 0, h, false);
    g.setGradientFill(gg);
    g.fillRoundedRectangle(0, 0, w, h, 3.0f);
    g.setColour(Colour(0xff184d30).withAlpha(0.28f));
    for (float x = 6; x < w; x += 6) g.drawVerticalLine((int)x, 1, h - 1);
    for (float y = 6; y < h; y += 6) g.drawHorizontalLine((int)y, 1, w - 1);
}
static void drawLedGlare(Graphics& g, float w, float h) {
    Path p; p.startNewSubPath(0, 0); p.lineTo(w*0.58f, 0); p.lineTo(w*0.28f, h); p.lineTo(0, h); p.closeSubPath();
    ColourGradient gg(Colours::white.withAlpha(0.09f), 0, 0, Colours::white.withAlpha(0.01f), w*0.4f, h, false);
    g.setGradientFill(gg); g.fillPath(p);
}

String EnvelopePanel::pname(bool rate, int i) const {
    return rate ? IDs::egRate.op(opIndex).idx(i).name
                : IDs::egLevel.op(opIndex).idx(i).name;
}
int EnvelopePanel::readParam(const String &name) const {
    auto *p = proc.parameters.getParameter(name);
    return p ? (int)std::round(p->convertFrom0to1(p->getValue())) : 0;
}
void EnvelopePanel::writeParam(const String &name, int value) {
    auto *p = proc.parameters.getParameter(name);
    if (!p) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1((float)value));
    p->endChangeGesture();
}
void EnvelopePanel::readEnv(int op, int r[4], int l[4]) const {
    for (int i=0;i<4;i++) {
        r[i] = readParam(IDs::egRate.op(op).idx(i).name);
        l[i] = readParam(IDs::egLevel.op(op).idx(i).name);
    }
}
void EnvelopePanel::points(const int r[4], const int l[4], float *xs, float *ys) const {
    int h = getHeight() - 70;
    double d[4], ko, rel = 0;
    d[0]=getDuration(r[0],l[3],l[0]); d[1]=getDuration(r[1],l[0],l[1]); d[2]=getDuration(r[2],l[1],l[2]);
    ko = d[0]+d[1]+d[2];
    d[3]=getDuration(r[3],l[2],l[3]); rel = d[3];
    ko += 10.0;
    double w = getWidth() / (ko + rel);
    xs[0]=0;            ys[0]=h - h/99.0f*l[3];
    xs[1]=d[0]*w;       ys[1]=h - h/99.0f*l[0];
    xs[2]=(d[0]+d[1])*w;ys[2]=h - h/99.0f*l[1];
    xs[3]=(d[0]+d[1]+d[2])*w; ys[3]=h - h/99.0f*l[2];
    xs[4]=ko*w;         ys[4]=ys[3];
    xs[5]=(d[0]+d[1]+d[2]+ko+d[3])*w; ys[5]=ys[0];
}

EnvelopePanel::EnvelopePanel(DexedAudioProcessor &proc, int opIndex)
    : proc(proc), opIndex(opIndex) {
    for (auto* label : { &rateLabel, &levelLabel })
    {
        label->setJustificationType(Justification::centred);
        label->setColour(Label::textColourId, Colour(0xffcfd6e0));
        label->setFont(Font(FontOptions().withHeight(11.0f).withStyle("Bold")));
        addAndMakeVisible(*label);
    }
    rateLabel.setText("Env Rate", dontSendNotification);
    levelLabel.setText("Env Level", dontSendNotification);

    for (int i=0;i<8;i++) {
        bool rate = i < 4;
        int idx = rate ? i : i-4;
        knobs[i].setSliderStyle(Slider::RotaryVerticalDrag);
        knobs[i].setRange(0, 99, 1);
        knobs[i].setTextBoxStyle(Slider::TextBoxBelow, false, 30, 12);
        knobs[i].setTooltip(String(rate ? "EG Rate " : "EG Level ") + String(idx+1));
        knobs[i].setValue(readParam(pname(rate, idx)), dontSendNotification);
        knobs[i].onValueChange = [this, i]() {
            writeParam(pname(i < 4, i % 4), (int)knobs[i].getValue());
        };
        addAndMakeVisible(knobs[i]);
    }
    copyBtn.onClick  = [this]() { this->proc.copyToClipboard(5 - this->opIndex); };
    pasteBtn.onClick = [this]() { this->proc.pasteEnvFromClipboard(5 - this->opIndex); };
    addAndMakeVisible(copyBtn);
    addAndMakeVisible(pasteBtn);
    startTimerHz(30);
}
EnvelopePanel::~EnvelopePanel() { stopTimer(); }

void EnvelopePanel::timerCallback() {
    for (int i=0;i<8;i++) {
        bool rate = i < 4;
        int v = readParam(pname(rate, rate ? i : i-4));
        if ((int)knobs[i].getValue() != v)
            knobs[i].setValue(v, dontSendNotification);
    }
    repaint();
}
void EnvelopePanel::resized() {
    copyBtn.setBounds(getWidth()-52, 4, 22, 16);
    pasteBtn.setBounds(getWidth()-26, 4, 22, 16);
    int colW = getWidth() / 8;
    rateLabel.setBounds(0, getHeight() - 68, colW * 4, 16);
    levelLabel.setBounds(colW * 4, getHeight() - 68, colW * 4, 16);
    for (int i=0;i<8;i++)
        knobs[i].setBounds(i*colW + 2, getHeight()-50, colW-4, 46);
}

void EnvelopePanel::paint(Graphics &g) {
    float fw = (float)getWidth();
    float fh = (float)getHeight() - 70.0f;
    int h = (int)fh;
    DXLookNFeel::drawMetalSurface(g, Rectangle<float>(0.0f, fh, fw, 70.0f),
                                  0x6700u + (std::uint32_t)opIndex);
    drawLedBg(g, fw, fh);

    int r[4], l[4];
    // ghost degli altri 5
    for (int op=0; op<6; op++) {
        if (op == opIndex) continue;
        readEnv(op, r, l);
        float xs[6], ys[6];
        points(r, l, xs, ys);
        Path p; p.startNewSubPath(xs[0], ys[0]);
        for (int i=1;i<6;i++) p.lineTo(xs[i], ys[i]);
        g.setColour(ENV_COLORS[op].withAlpha(0.10f));
        g.strokePath(p, PathStrokeType(1.2f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    readEnv(opIndex, r, l);
    float xs[6], ys[6];
    points(r, l, xs, ys);
    Path line; line.startNewSubPath(xs[0], ys[0]);
    for (int i=1;i<6;i++) line.lineTo(xs[i], ys[i]);
    Path fill(line); fill.lineTo(fw, fh); fill.lineTo(0, fh); fill.closeSubPath();
    ColourGradient eg(ENV_COLORS[opIndex].withAlpha(0.30f), 0, 0,
                       ENV_COLORS[opIndex].withAlpha(0.03f), 0, fh, false);
    g.setGradientFill(eg); g.fillPath(fill);
    g.setColour(ENV_COLORS[opIndex].withAlpha(0.35f));
    g.strokePath(line, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(ENV_COLORS[opIndex].brighter());
    g.strokePath(line, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    for (int i=0;i<6;i++) {
        g.setColour(ENV_COLORS[opIndex]);
        g.fillEllipse(xs[i]-2.5f, ys[i]-2.5f, 5, 5);
    }
    g.setColour(ENV_COLORS[opIndex].brighter());
    g.setFont(Font(FontOptions().withHeight(12.0f).withStyle("Bold")));
    g.drawText("OP" + String(opIndex+1), 6, 4, 60, 16, Justification::left, true);
    drawLedGlare(g, fw, fh);
    DXLookNFeel::drawHardwareBevel(g, getLocalBounds().toFloat());
}

EnvelopeEditorComponent::EnvelopeEditorComponent(DexedAudioProcessor &proc) {
    for (int i=0;i<6;i++) {
        panels[i] = std::make_unique<EnvelopePanel>(proc, i);
        addAndMakeVisible(panels[i].get());
    }
}
void EnvelopeEditorComponent::resized() {
    float w = (float)getWidth(), h = (float)getHeight();
    float pw = (w - 20) / 3, ph = (h - 20) / 2;
    for (int i=0;i<6;i++)
        panels[i]->setBounds((int)(10 + (i%3)*pw), (int)(10 + (i/3)*ph), (int)pw - 4, (int)ph - 4);
}