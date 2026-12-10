#include "EnvelopeEditorComponent.h"
#include "EnvDisplay.h"
#include "../../PluginProcessor.h"
#include "../DXLookNFeel.h"
#include "parameter/Model.h"

static const Colour ENV_COLORS[6] = {
    Colour(0xff39ff14), // OP1 verde
    Colour(0xffffb733), // OP2 ambra
    Colour(0xff00e5ff), // OP3 ciano
    Colour(0xffff4da6), // OP4 magenta
    Colour(0xffffe14d), // OP5 giallo
    Colour(0xffff6647)  // OP6 arancio
};

static void drawLedScreenBackground(Graphics& g, float w, float h) {
    ColourGradient glassGrad(Colour(0xff07130d), 0.0f, 0.0f,
                             Colour(0xff030805), 0.0f, h, false);
    g.setGradientFill(glassGrad);
    g.fillRoundedRectangle(0.0f, 0.0f, w, h, 3.0f);
    g.setColour(Colour(0xff184d30).withAlpha(0.28f));
    for (float gx = 6.0f; gx < w; gx += 6.0f)
        g.drawVerticalLine((int)gx, 1.0f, h - 1.0f);
    for (float gy = 6.0f; gy < h; gy += 6.0f)
        g.drawHorizontalLine((int)gy, 1.0f, w - 1.0f);
}

static void drawLedGlassReflection(Graphics& g, float w, float h) {
    Path glare;
    glare.startNewSubPath(0.0f, 0.0f);
    glare.lineTo(w * 0.58f, 0.0f);
    glare.lineTo(w * 0.28f, h);
    glare.lineTo(0.0f, h);
    glare.closeSubPath();
    ColourGradient glareGrad(Colours::white.withAlpha(0.09f), 0.0f, 0.0f,
                             Colours::white.withAlpha(0.01f), w * 0.4f, h, false);
    g.setGradientFill(glareGrad);
    g.fillPath(glare);
}

EnvelopePanel::EnvelopePanel(DexedAudioProcessor &processor, int opIndex)
    : processor(processor), opIndex(opIndex) {
    for (int i=0; i<4; i++) {
        rates[i].referTo(processor.parameters, IDs::egRate.op(opIndex).idx(i).name);
        levels[i].referTo(processor.parameters, IDs::egLevel.op(opIndex).idx(i).name);
        for (int op=0; op<6; op++) {
            allRates[op][i].referTo(processor.parameters, IDs::egRate.op(op).idx(i).name);
            allLevels[op][i].referTo(processor.parameters, IDs::egLevel.op(op).idx(i).name);
        }
    }
    copyButton = std::make_unique<juce::TextButton>("C");
    addAndMakeVisible(copyButton.get());
    copyButton->onClick = [this]() { this->processor.copyToClipboard(this->opIndex); };
    pasteButton = std::make_unique<juce::TextButton>("P");
    addAndMakeVisible(pasteButton.get());
    pasteButton->onClick = [this]() { this->processor.pasteEnvFromClipboard(this->opIndex); };
    binder = std::make_unique<AudioComponentContainer>(*this, processor.parameters);
    for (int i=0; i<4; i++) {
        auto r = std::make_unique<DXSlider>(IDs::egRate.op(opIndex).idx(i).name);
        r->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        r->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 30, 12);
        r->setTooltip("EG Rate " + String(i+1));
        envSliders[i] = r.get();
        binder->addAndAttach(std::move(r));
        auto l = std::make_unique<DXSlider>(IDs::egLevel.op(opIndex).idx(i).name);
        l->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        l->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 30, 12);
        l->setTooltip("EG Level " + String(i+1));
        envSliders[i+4] = l.get();
        binder->addAndAttach(std::move(l));
    }
}

EnvelopePanel::~EnvelopePanel() {
    binder->freeAttachments();
}
void EnvelopePanel::resized() {
    copyButton->setBounds(getWidth()-52, 4, 22, 16);
    pasteButton->setBounds(getWidth()-26, 4, 22, 16);
    int colW = getWidth() / 8;
    for (int i=0; i<8; i++)
        envSliders[i]->setBounds(i*colW + 2, getHeight()-50, colW-4, 46);
}

void EnvelopePanel::paint(juce::Graphics &g) {
    float fw = (float)getWidth();
    float fh = (float)getHeight() - 56.0f;
    int h = (int)fh;

    drawLedScreenBackground(g, fw, fh);

    auto computePoints = [&](CachedParameter<int>* r, CachedParameter<int>* l, float* xs, float* ys) {
        double d[4];
        double keyoff = 0.0;
        double release = 0.0;
        d[0] = getEnvDuration(r[0], l[3], l[0]);
        d[1] = getEnvDuration(r[1], l[0], l[1]);
        d[2] = getEnvDuration(r[2], l[1], l[2]);
        double ko = d[0] + d[1] + d[2];
        if (ko > keyoff) keyoff = ko;
        d[3] = getEnvDuration(r[3], l[2], l[3]);
        if (d[3] > release) release = d[3];
        keyoff += 10.0;
        double w = getWidth() / (keyoff + release);
        xs[0] = 0.0f;
        ys[0] = (float)(h - h / 99.0 * l[3]);
        xs[1] = (float)(d[0] * w);
        ys[1] = (float)(h - h / 99.0 * l[0]);
        xs[2] = (float)((d[0] + d[1]) * w);
        ys[2] = (float)(h - h / 99.0 * l[1]);
        xs[3] = (float)((d[0] + d[1] + d[2]) * w);
        ys[3] = (float)(h - h / 99.0 * l[2]);
        xs[4] = (float)(keyoff * w);
        ys[4] = ys[3];
        xs[5] = (float)((d[0] + d[1] + d[2] + keyoff + d[3]) * w);
        ys[5] = ys[0];
    };

    // GHOSTING: gli altri 5 inviluppi, trasparenti, non modificabili
    for (int op=0; op<6; op++) {
        if (op == opIndex) continue;
        float xs[6], ys[6];
        computePoints(allRates[op], allLevels[op], xs, ys);
        Path p;
        p.startNewSubPath(xs[0], ys[0]);
        for (int i=1; i<6; i++)
            p.lineTo(xs[i], ys[i]);
        g.setColour(ENV_COLORS[op].withAlpha(0.10f));
        g.strokePath(p, PathStrokeType(1.2f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // INVILUPPO ATTIVO di questo pannello
    float xs[6], ys[6];
    computePoints(rates, levels, xs, ys);

    Path linePath;
    linePath.startNewSubPath(xs[0], ys[0]);
    for (int i=1; i<6; i++)
        linePath.lineTo(xs[i], ys[i]);

    Path fillPath(linePath);
    fillPath.lineTo(fw, fh);
    fillPath.lineTo(0.0f, fh);
    fillPath.closeSubPath();

    ColourGradient envGrad(ENV_COLORS[opIndex].withAlpha(0.30f), 0.0f, 0.0f,
                            ENV_COLORS[opIndex].withAlpha(0.03f), 0.0f, fh, false);
    g.setGradientFill(envGrad);
    g.fillPath(fillPath);

    // Alone + nucleo luminoso
    g.setColour(ENV_COLORS[opIndex].withAlpha(0.35f));
    g.strokePath(linePath, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(ENV_COLORS[opIndex].brighter());
    g.strokePath(linePath, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));

    // Nodi (breakpoint)
    for (int i=0; i<6; i++) {
        g.setColour(ENV_COLORS[opIndex]);
        g.fillEllipse(xs[i] - 2.5f, ys[i] - 2.5f, 5.0f, 5.0f);
    }

    // Etichetta pannello
    g.setColour(ENV_COLORS[opIndex].brighter());
    g.setFont(juce::Font(juce::FontOptions().withHeight(12.0f).withStyle("Bold")));
    g.drawText("OP" + String(opIndex + 1), 6, 4, 60, 16, Justification::left, true);

    drawLedGlassReflection(g, fw, fh);
}

EnvelopeEditorComponent::EnvelopeEditorComponent(DexedAudioProcessor &processor) {
    for (int i=0; i<6; i++) {
        panels[i] = std::make_unique<EnvelopePanel>(processor, i);
        addAndMakeVisible(panels[i].get());
    }
    startTimer(30);
}
EnvelopeEditorComponent::~EnvelopeEditorComponent() {
    stopTimer();
}
void EnvelopeEditorComponent::timerCallback() {
    if (!isVisible()) return;
    for (int i=0; i<6; i++)
        panels[i]->repaint();
}

void EnvelopeEditorComponent::resized() {
    float w = (float)getWidth();
    float h = (float)getHeight();
    float panelW = (w - 20.0f) / 3.0f;
    float panelH = (h - 20.0f) / 2.0f;
    for (int i=0; i<6; i++) {
        int row = i / 3;
        int col = i % 3;
        float x = 10.0f + col * panelW;
        float y = 10.0f + row * panelH;
        panels[i]->setBounds((int)x, (int)y, (int)panelW - 4, (int)panelH - 4);
    }
}