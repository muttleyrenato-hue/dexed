

#include "OperatorEditor.h"
#include "PluginEditor.h"
#include "component/OperatorDisplay.h"
#include "util/ContextMenuAdapter.h"

#ifndef M_LN10
#define M_LN10 2.30258509299404568402
#endif

class OperatorSwitch : public ToggleButton {
    Image image;
public :
    OperatorSwitch(juce::String name) : ToggleButton(name) {
        SharedResourcePointer<DXLookNFeel> lookAndFeel;
        image = lookAndFeel->imageSwitchOperator;
        setSize(32, 32);
    }

    void paintButton(Graphics& g, bool isMouseOverButton, bool isButtonDown) override {
        g.drawImage(image, 0, 0, 32, 32, 0, getToggleState() ? 0 : 64, 64, 64);
    }
};

//[/MiscUserDefs]


class OperatorContextMenu : public ContextMenuAdapter {
    int op;
public:
    OperatorContextMenu(DexedAudioProcessor &processor, int op) : ContextMenuAdapter(processor), op(op) {
    }

    void addSpecificItems(PopupMenu &menu, juce::Component *source) override {
        menu.addItem("Copy Operator Values", [this] {
            processor.copyToClipboard(op);
        });
        menu.addItem("Paste Envelope Values", DexedClipboard().isOperatorData(), false, [this] {
            processor.pasteEnvFromClipboard(op);
        });
        menu.addItem("Paste Operator Values", DexedClipboard().isOperatorData(), false, [this] {
            processor.pasteOpFromClipboard(op);
        });
        menu.addSeparator();
    }
};

//==============================================================================
OperatorEditor::OperatorEditor(DexedAudioProcessor &processor, int num) : processor(processor), internalOp(num) {
    SharedResourcePointer<DXLookNFeel> lookAndFeel;

    binder = std::make_unique<AudioComponentContainer>(*this, processor.parameters);
    opNum << num + 1;
    internalOp = 5-num;
    setTitle("Operator " + opNum);
    setFocusContainerType(FocusContainerType::focusContainer);

    std::unique_ptr<DXSlider> eglevel[4];
    std::unique_ptr<DXSlider> egrate[4];
    for (int i=0; i<4; i++) {
        eglevel[i] = std::make_unique<DXSlider>(IDs::egLevel.op(num).idx(i).name);
        egrate[i] = std::make_unique<DXSlider>(IDs::egRate.op(num).idx(i).name);
        eglevel[i]->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        eglevel[i]->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
        egrate[i]->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        egrate[i]->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    }

    eglevel[0]->setExplicitFocusOrder(4);
    eglevel[0]->setBounds(5, 128, 34, 30);
    binder->addAndAttach(std::move(eglevel[0]));
    eglevel[1]->setExplicitFocusOrder(6);
    eglevel[1]->setBounds(33, 128, 34, 30);
    binder->addAndAttach(std::move(eglevel[1]));
    eglevel[2]->setExplicitFocusOrder(8);
    eglevel[2]->setBounds(61, 128, 34, 30);
    binder->addAndAttach(std::move(eglevel[2]));
    eglevel[3]->setExplicitFocusOrder(10);
    eglevel[3]->setBounds(89, 128, 34, 30);
    binder->addAndAttach(std::move(eglevel[3]));
    egrate[0]->setExplicitFocusOrder(5);
    egrate[0]->setBounds(5, 170, 34, 30);
    binder->addAndAttach(std::move(egrate[0]));
    egrate[1]->setExplicitFocusOrder(7);
    egrate[1]->setBounds(33, 170, 34, 30);
    binder->addAndAttach(std::move(egrate[1]));
    egrate[2]->setExplicitFocusOrder(9);
    egrate[2]->setBounds(61, 170, 34, 30);
    binder->addAndAttach(std::move(egrate[2]));
    egrate[3]->setExplicitFocusOrder(11);
    egrate[3]->setBounds(89, 170, 34, 30);
    binder->addAndAttach(std::move(egrate[3]));

    auto opLevel = std::make_unique<DXSlider>(IDs::outputLevel.op(num).name);
    opLevel->setExplicitFocusOrder(15);
    opLevel->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    opLevel->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    opLevel->setBounds(245, 76, 34, 34);
    binder->addAndAttach(std::move(opLevel));

    auto opFine = std::make_unique<DXSlider>(IDs::frequencyFine.op(num).name);
    opFine->setExplicitFocusOrder(3);
    opFine->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    opFine->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    opFine->setBounds(78, 35, 34, 34);
    binder->addAndAttach(std::move(opFine));

    auto opCoarse = std::make_unique<DXSlider>(IDs::frequencyCoarse.op(num).name);
    opCoarse->setExplicitFocusOrder(2);
    opCoarse->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    opCoarse->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    opCoarse->setBounds(43, 35, 34, 34);
    binder->addAndAttach(std::move(opCoarse));

    auto detune = std::make_unique<DXSlider>(IDs::detune.op(num).name);
    detune->setExplicitFocusOrder(1);
    detune->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    detune->setTextBoxStyle(juce::Slider::NoTextBox, true, 80, 20);
    detune->setBounds(6, 35, 34, 34);
    binder->addAndAttach(std::move(detune));

    auto sclLeftLevel = std::make_unique<DXSlider>(IDs::lScaleDepth.op(num).name);
    sclLeftLevel->setTooltip(TRANS("Keyboard Scale Level Left Depth "));
    sclLeftLevel->setExplicitFocusOrder(16);
    sclLeftLevel->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    sclLeftLevel->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    sclLeftLevel->setBounds(131, 115, 34, 34);
    binder->addAndAttach(std::move(sclLeftLevel));

    auto sclRightLevel = std::make_unique<DXSlider>(IDs::rScaleDepth.op(num).name);
    sclRightLevel->setTooltip(TRANS("Keyboard Scale Level Right Depth "));
    sclRightLevel->setExplicitFocusOrder(18);
    sclRightLevel->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    sclRightLevel->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    sclRightLevel->setBounds(241, 115, 34, 34);
    binder->addAndAttach(std::move(sclRightLevel));

    auto sclLvlBrkPt = std::make_unique<DXSlider>(IDs::breakpoint.op(num).name);
    sclLvlBrkPt->setTooltip(TRANS("Scale Level Breakpoint"));
    sclLvlBrkPt->setExplicitFocusOrder(17);
    sclLvlBrkPt->setSliderStyle(juce::Slider::LinearHorizontal);
    sclLvlBrkPt->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    sclLvlBrkPt->setBounds(167, 130, 72, 24);
    binder->addAndAttach(std::move(sclLvlBrkPt));

    auto sclRateScaling = std::make_unique<DXSlider>(IDs::rateScaling.op(num).name);
    sclRateScaling->setTooltip(TRANS("Keyboard Rate Scaling"));
    sclRateScaling->setExplicitFocusOrder(20);
    sclRateScaling->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    sclRateScaling->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    sclRateScaling->setBounds(186, 179, 34, 34);
    binder->addAndAttach(std::move(sclRateScaling));

    auto keyVelSens = std::make_unique<DXSlider>(IDs::keyVelocity.op(num).name);
    keyVelSens->setExplicitFocusOrder(14);
    keyVelSens->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    keyVelSens->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    keyVelSens->setBounds(204, 76, 34, 34);
    binder->addAndAttach(std::move(keyVelSens));

    auto ampModeSens = std::make_unique<DXSlider>(IDs::ampModeSens.op(num).name);
    ampModeSens->setExplicitFocusOrder(13);
    ampModeSens->setSliderStyle(juce::Slider::RotaryVerticalDrag);
    ampModeSens->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
    ampModeSens->setBounds(140, 76, 34, 34);
    binder->addAndAttach(std::move(ampModeSens));

    opMode = std::make_unique<juce::ToggleButton>(IDs::mode.op(num).name);
    opMode->setExplicitFocusOrder(12);
    opMode->setButtonText(juce::String());
    opMode->setBounds(146, 19, 48, 26);
    opMode->onClick = [this](){
        repaint();
    };

    addAndMakeVisible(opMode.get());
    binder->attach(opMode.get());

    auto kbdLeftCurve = std::make_unique<ComboBoxImage>();
    kbdLeftCurve->setName(IDs::lKeyScale.op(internalOp).name);
    kbdLeftCurve->setExplicitFocusOrder(19);
    kbdLeftCurve->setBounds(128, 170, 36, 26);
    binder->attach(kbdLeftCurve.get());
    int posLeft[] = {0,5,4,3};
    kbdLeftCurve->setImage(lookAndFeel->imageScaling, posLeft);
    binder->add(std::move(kbdLeftCurve));

    auto kbdRightCurve = std::make_unique<ComboBoxImage>();
    kbdRightCurve->setName(IDs::rKeyScale.op(internalOp).name);
    kbdRightCurve->setExplicitFocusOrder(21);
    kbdRightCurve->setBounds(240, 170, 36, 26);
    binder->attach(kbdRightCurve.get());
    int posRight[] = {3,2,1,0};
    kbdRightCurve->setImage(lookAndFeel->imageScaling, posRight);
    binder->add(std::move(kbdRightCurve));

    auto operatorDetails = std::make_unique<OperatorDisplay>(processor.parameters, num);
    operatorDetails->setBounds(16, 15, 92, 19);
    binder->add(std::move(operatorDetails));

    opSwitch = std::make_unique<OperatorSwitch>(IDs::on.op(5-internalOp).name);
    addAndMakeVisible(opSwitch.get());
    opSwitch->setTitle("Operator switch");
    opSwitch->setBounds(226, 13, 64, 32);
    binder->attach(opSwitch.get());

    envDisplay = std::make_unique<EnvDisplay>(processor.parameters, num);
    addAndMakeVisible(envDisplay.get());
    envDisplay->setBounds(16, 83, 94, 30);

    vu = std::make_unique<VuMeter>();
    addAndMakeVisible(vu.get());
    vu->setBounds(132, 52, 140, 8);

    light = lookAndFeel->imageLight;
    background = lookAndFeel->imageOperator;

    contextMenuAdapter = std::make_unique<OperatorContextMenu>(processor, internalOp);
    addMouseListener(contextMenuAdapter.get(), true);
    setWantsKeyboardFocus(true);
}

OperatorEditor::~OperatorEditor() {
    envDisplay = nullptr;
    vu = nullptr;
    contextMenuAdapter = nullptr;
}

//==============================================================================
void OperatorEditor::paint(juce::Graphics& g) {
    auto bounds = Rectangle<float>(2.0f, 2.0f, 283.0f, 214.0f);

    // 1. Piastra metallica 3D del modulo operatore (gradiente luce dall'alto)
    ColourGradient plateGrad(Colour(0xff3f3f3f), 0.0f, bounds.getY(),
                             Colour(0xff292929), 0.0f, bounds.getBottom(), false);
    g.setGradientFill(plateGrad);
    g.fillRoundedRectangle(bounds, 5.0f);
    DXLookNFeel::drawSurfaceGrain(g, bounds, 0x6100u + (std::uint32_t)internalOp);

    // 2. Smussatura (bevel) 3D del bordo metallico
    g.setColour(Colours::white.withAlpha(0.14f));
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
    g.setColour(Colours::black.withAlpha(0.8f));
    g.drawRoundedRectangle(bounds.expanded(1.0f), 5.5f, 1.2f);

    // 3. Quattro viti hardware realistiche agli angoli del modulo
    auto drawScrew = [&g](float cx, float cy) {
        g.setColour(Colours::black.withAlpha(0.85f));
        g.fillEllipse(cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);
        ColourGradient screwGrad(Colour(0xff6b727d), cx - 2.5f, cy - 2.5f,
                                 Colour(0xff1f2226), cx + 2.5f, cy + 2.5f, false);
        g.setGradientFill(screwGrad);
        g.fillEllipse(cx - 3.4f, cy - 3.4f, 6.8f, 6.8f);
        g.setColour(Colour(0xff0d0e10));
        g.drawLine(cx - 2.0f, cy - 1.5f, cx + 2.0f, cy + 1.5f, 1.1f);
        g.drawLine(cx - 1.5f, cy + 2.0f, cx + 1.5f, cy - 2.0f, 1.1f);
    };
    drawScrew(10.0f, 10.0f);
    drawScrew(277.0f, 10.0f);
    drawScrew(10.0f, 208.0f);
    drawScrew(277.0f, 208.0f);

    // 4. Linea divisoria incisa tra sezione Pitch/Freq e sezione EG/Mod
    g.setColour(Colours::black.withAlpha(0.6f));
    g.drawHorizontalLine(86, 10.0f, 277.0f);
    g.setColour(Colours::white.withAlpha(0.07f));
    g.drawHorizontalLine(87, 10.0f, 277.0f);

    // 5. Cornice 3D incassata perfettamente attorno allo schermo inviluppo (EnvDisplay)
    auto envRect = envDisplay->getBounds().toFloat().expanded(2.0f);
    g.setColour(Colour(0xff07090a));
    g.fillRoundedRectangle(envRect, 3.0f);
    g.setColour(Colours::black.withAlpha(0.9f));
    g.drawRoundedRectangle(envRect, 3.0f, 1.2f);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.drawLine(envRect.getX() + 2.0f, envRect.getBottom() + 0.5f, envRect.getRight() - 2.0f, envRect.getBottom() + 0.5f, 1.0f);

        // 6. Display Frequenza (f =) centrato sia orizzontalmente che verticalmente (Punto 1)
    auto freqRect = Rectangle<float>(16.0f, 15.0f, 92.0f, 19.0f);
    g.setColour(Colour(0xff07130d));
    g.fillRoundedRectangle(freqRect, 2.5f);
    g.setColour(Colours::black.withAlpha(0.9f));
    g.drawRoundedRectangle(freqRect, 2.5f, 1.0f);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.drawLine(freqRect.getX() + 2.0f, freqRect.getBottom() + 0.5f, freqRect.getRight() - 2.0f, freqRect.getBottom() + 0.5f, 0.8f);

    // 7. Serigrafie tecniche anni '80 ad alta nitidezza
    g.setFont(juce::Font(juce::FontOptions().withHeight(10.5f).withStyle("Bold")));
    g.setColour(Colour(0xffcfd6e0));

    // Etichette riga superiore
    g.drawText("Ratio", 108, 8, 46, 14, Justification::centred, false);
    g.drawText("Fixed", 178, 8, 46, 14, Justification::centred, false);

    // Etichette manopole frequenza
    g.drawText("Tune", 8, 70, 36, 12, Justification::centred, false);
    g.drawText("Coarse", 43, 70, 42, 12, Justification::centred, false);
    g.drawText("Fine", 84, 70, 36, 12, Justification::centred, false);

    // Etichette modulazione e livello
    g.drawText("A Mod Sens", 129, 61, 56, 12, Justification::centred, false);
    g.drawText("Key Vel", 200, 61, 42, 12, Justification::centred, false);
    g.drawText("Level", 244, 61, 36, 12, Justification::centred, false);

    // Etichette Inviluppo (EG)
    g.setColour(Colour(0xff8e99a8));
    g.drawText("EG Level", 0, 114, 130, 12, Justification::centred, false);
    g.setColour(Colour(0xffcfd6e0));
    g.drawText("1", 5, 158, 34, 12, Justification::centred, false);
    g.drawText("2", 33, 158, 34, 12, Justification::centred, false);
    g.drawText("3", 61, 158, 34, 12, Justification::centred, false);
    g.drawText("4", 89, 158, 34, 12, Justification::centred, false);
    g.setColour(Colour(0xff8e99a8));
    g.drawText("EG Rate", 0, 202, 118, 12, Justification::centred, false);

    // Etichette Keyboard Scaling (Punto 2: L Depth e R Depth centrati sotto i rispettivi knobs)
    g.setColour(Colour(0xffcfd6e0));
    g.drawText("Breakpoint", 173, 115, 64, 12, Justification::centred, false);
    g.drawText("L Depth", 124, 151, 48, 12, Justification::centred, false);
    g.drawText("R Depth", 234, 151, 48, 12, Justification::centred, false);
    g.drawText("Rate Scaling", 169, 164, 68, 12, Justification::centred, false);
    g.drawText("Curve", 123, 198, 46, 12, Justification::centred, false);
    g.drawText("Curve", 235, 198, 46, 12, Justification::centred, false);


    // 8. Numero Operatore illuminato in alto a destra
    if (opSwitch->getToggleState())
    {
        g.setColour(Colour(0xff00ff66).withAlpha(0.25f));
        g.setFont(juce::Font(juce::FontOptions().withHeight(29.0f).withStyle("Bold")));
        g.drawText(opNum, 249, 13, 32, 32, Justification::centred, true);
        g.setColour(Colour(0xff39ff14));
    }
    else
    {
        g.setColour(Colour(0xff3b4048));
    }
    g.setFont(juce::Font(juce::FontOptions().withHeight(28.0f).withStyle("Bold")));
    g.drawText(opNum, 250, 14, 30, 30, Justification::centred, true);

    // 9. Due LED fisici reali per Ratio / Fixed
    bool state = opMode->getToggleState();
    auto drawLed = [&g](float lx, float ly, bool active) {
        g.setColour(Colour(0xff090a0c));
        g.fillEllipse(lx - 3.0f, ly - 3.0f, 6.0f, 6.0f);
        if (active)
        {
            g.setColour(Colour(0xffff9d00).withAlpha(0.25f));
            g.fillEllipse(lx - 4.0f, ly - 4.0f, 8.0f, 8.0f);
            g.setColour(Colour(0xffffb733));
            g.fillEllipse(lx - 2.0f, ly - 2.0f, 4.0f, 4.0f);
            g.setColour(Colours::white.withAlpha(0.8f));
            g.fillEllipse(lx - 1.0f, ly - 1.0f, 1.5f, 1.5f);
        }
        else
        {
            g.setColour(Colour(0xff3a2408));
            g.fillEllipse(lx - 2.0f, ly - 2.0f, 4.0f, 4.0f);
        }
    };
    drawLed(128.0f, 25.0f, state);
    drawLed(199.0f, 25.0f, !state);
}

void OperatorEditor::resized() {
    //[UserPreResize] Add your own custom resize code here..
    //[/UserPreResize]

    //[UserResized] Add your own custom resize handling here..
    //[/UserResized]
}

//[MiscUserCode] You can add your own definitions of your custom methods or any other code here...

void OperatorEditor::updateGain(float v) {
    vu->v = v;
    vu->repaint();
}

void OperatorEditor::updateDisplay() {
}


void OperatorEditor::updateEnvPos(char pos) {
    envDisplay->vPos = pos;
    envDisplay->repaint();
}

void OperatorEditor::mouseDown(const MouseEvent &event) {

}

void OperatorEditor::toggleOpSwitch() {
    opSwitch->setToggleState(!opSwitch->getToggleState(), dontSendNotification);
}

//[/MiscUserCode]


//==============================================================================
#if 0
/*  -- Projucer information section --

    This is where the Projucer stores the metadata that describe this GUI layout, so
    make changes in here at your peril!

BEGIN_JUCER_METADATA

<JUCER_COMPONENT documentType="Component" className="OperatorEditor" componentName=""
                 parentClasses="public Component" constructorParams="" variableInitialisers=""
                 snapPixels="2" snapActive="0" snapShown="1" overlayOpacity="0.330"
                 fixedSize="1" initialWidth="287" initialHeight="218">
  <BACKGROUND backgroundColour="ffffff"/>
  <SLIDER name="egl1" id="dc070cc41347df47" memberName="s_egl1" virtualName=""
          explicitFocusOrder="4" pos="5 128 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egl2" id="66f5195e9c374029" memberName="s_egl2" virtualName=""
          explicitFocusOrder="6" pos="33 128 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egl3" id="9d57bd53203dcdb4" memberName="s_egl3" virtualName=""
          explicitFocusOrder="8" pos="61 128 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egl4" id="4f7c3ece3ea2cf9c" memberName="s_egl4" virtualName=""
          explicitFocusOrder="10" pos="89 128 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egr1" id="2ca8137d80da46fb" memberName="s_egv1" virtualName=""
          explicitFocusOrder="5" pos="5 169 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egr3" id="4ad6d0c532d15973" memberName="s_egv2" virtualName=""
          explicitFocusOrder="7" pos="33 169 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egr3" id="8a2027f9ede16b4f" memberName="s_egv3" virtualName=""
          explicitFocusOrder="9" pos="61 169 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="egr4" id="8c04f1c943d837e8" memberName="s_egv4" virtualName=""
          explicitFocusOrder="11" pos="89 169 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="opLevel" id="f8521c8214fb8993" memberName="opLevel" virtualName=""
          explicitFocusOrder="15" pos="245 76 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="opFine" id="e445aa61bd6cddcb" memberName="opFine" virtualName=""
          explicitFocusOrder="3" pos="78 24 34 34" min="0.0" max="99.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <SLIDER name="opCoarse" id="4eec63d30d7488d2" memberName="opCoarse" virtualName=""
          explicitFocusOrder="2" pos="43 24 34 34" min="0.0" max="31.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="1"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="khz" id="eb961eed8902a6fc" memberName="khzDisplay" virtualName=""
         explicitFocusOrder="0" pos="15 10 95 10" bkgCol="6a000000" textCol="ffffffff"
         outlineCol="0" edTextCol="ff000000" edBkgCol="0" labelText="1,000 kHz"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="12.6" kerning="0.0" bold="0"
         italic="0" justification="36"/>
  <SLIDER name="detune" id="f093ec8defca2fc2" memberName="detune" virtualName=""
          explicitFocusOrder="1" pos="6 24 34 34" min="-7.0" max="7.0"
          int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox" textBoxEditable="0"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <GENERICCOMPONENT name="envDisplay" id="b18856de924c6340" memberName="envDisplay"
                    virtualName="" explicitFocusOrder="0" pos="16 83 94 30" class="EnvDisplay"
                    params=""/>
  <SLIDER name="sclLeftLevel" id="bd6f338ae68e454f" memberName="sclLeftLevel"
          virtualName="" explicitFocusOrder="16" pos="131 115 34 34" tooltip="Keyboard Scale Level Left Depth "
          min="0.0" max="99.0" int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox"
          textBoxEditable="1" textBoxWidth="80" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <SLIDER name="sclRightLevel" id="b9e23ed5187fc7e5" memberName="sclRightLevel"
          virtualName="" explicitFocusOrder="18" pos="241 115 34 34" tooltip="Keyboard Scale Level Right Depth "
          min="0.0" max="99.0" int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox"
          textBoxEditable="1" textBoxWidth="80" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <SLIDER name="sclLvlBrkPt" id="c563ac3116923bbc" memberName="sclLvlBrkPt"
          virtualName="" explicitFocusOrder="17" pos="178 130 54 24" tooltip="Scale Level Breakpoint"
          min="0.0" max="99.0" int="1.0" style="LinearHorizontal" textBoxPos="NoTextBox"
          textBoxEditable="1" textBoxWidth="80" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <SLIDER name="sclRateScaling" id="f0d17c8e09aa4c49" memberName="sclRateScaling"
          virtualName="" explicitFocusOrder="20" pos="186 179 34 34" tooltip="Keyboard Rate Scaling"
          min="0.0" max="7.0" int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox"
          textBoxEditable="1" textBoxWidth="80" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <SLIDER name="keyVelSens" id="21795d045d07602b" memberName="keyVelSens"
          virtualName="" explicitFocusOrder="14" pos="204 76 34 34" min="0.0"
          max="7.0" int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox"
          textBoxEditable="1" textBoxWidth="80" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <SLIDER name="ampModSens" id="634ceaa7b0f81a6c" memberName="ampModSens"
          virtualName="" explicitFocusOrder="13" pos="140 76 34 34" min="0.0"
          max="3.0" int="1.0" style="RotaryVerticalDrag" textBoxPos="NoTextBox"
          textBoxEditable="1" textBoxWidth="80" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <GENERICCOMPONENT name="vu" id="6f952594ea99dc1e" memberName="vu" virtualName=""
                    explicitFocusOrder="0" pos="132 52 140 8" class="VuMeter" params=""/>
  <TOGGLEBUTTON name="opMode" id="15db8e5c9dd13966" memberName="opMode" virtualName=""
                explicitFocusOrder="12" pos="146 19 48 26" buttonText="" connectedEdges="0"
                needsCallback="1" radioGroupId="0" state="0"/>
  <GENERICCOMPONENT name="kbdLeftCurve" id="ee4e60dfcd6cb790" memberName="kbdLeftCurve"
                    virtualName="" explicitFocusOrder="19" pos="128 170 36 26" class="ComboBoxImage"
                    params=""/>
  <GENERICCOMPONENT name="kbdRightCurve" id="f5ca44d67593488a" memberName="kbdRightCurve"
                    virtualName="" explicitFocusOrder="21" pos="240 170 36 26" class="ComboBoxImage"
                    params=""/>
</JUCER_COMPONENT>

END_JUCER_METADATA
*/
#endif


//[EndFile] You can add extra defines here...
//[/EndFile]

