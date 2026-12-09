/**
 *
 * Copyright (c) 2013-2024 Pascal Gauthier.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA.
 *
 */
 
#include <inttypes.h>
#include <stdint.h>

#include "DXLookNFeel.h"
#include "component/DXComponents.h"
#include "../debugger/Logger.h"
#include "PluginProcessor.h"

#define REG_COLOUR(id, value) setColour(id, value); colourMap.set(#id, id)

/*
// Loads an image from the file specified by ``path`` and 
// returns it. 
// Otherwise it returns ``nullptr``, if the image was not loaded successfully.
//
// I propose it for deprecation.
//
Image findImage(String path) {
    Image img;
    if ( path.length() <= 3 ) 
        return img;
    //File imgFile(path); // it might cause an assertion in juce_File.cpp
    File imgFile = File::getCurrentWorkingDirectory().getChildFile(path);
    img = ImageCache::getFromFile(imgFile);
    if (img.isNull()) {
        TRACE("img.isNull() == true: cannot load image from the path=%s", path.toRawUTF8());
    }
    return img;
}
*/


// Loads an image from the file specified by ``path`` and 
// strore it in variable ``image``, only if the image was 
// loaded successfully from the file.
// Otherwise, content of variable ``image`` is not altered.
void replaceImage(String path, Image &image) {
    Image img;
    if (path.length() <= 3) {
        return;
    }
    File imgFile = File::getCurrentWorkingDirectory().getChildFile(path);
    img = ImageCache::getFromFile(imgFile);
    if (!img.isNull()) {
        // check sizes
        int hnew = img.getHeight();
        int wnew = img.getWidth();        
        int horig = image.getHeight();
        int worig = image.getWidth();
        if (horig != hnew || worig != wnew) {
            TRACE("WARNING: new image sizes (h=%d,w=%d) differ from original ones (h=%d, w=%d)", hnew, wnew, horig, worig);
        }

        // store the new image
        // 
        // TODO: if we really do not want allow to replace the original image
        // with a new one having different size, then the  previous ``if`` statement 
        // should be supplemented with an ``else`` branch, and the following 
        // assignment should be moved into this ``else`` branch.
        image = img;
    }
    else {
        TRACE("ERROR: img.isNull() == true: cannot load image from the path=%s", path.toRawUTF8());
    }
}

DXLookNFeel::DXLookNFeel() {
    Colour ctrlBackground;
    
    DexedAudioProcessor::dexedAppDir.setAsCurrentWorkingDirectory();
    ctrlBackground = Colour(20,18,18);

    // WARNING! If you modify the colour IDs here, please actualize the file ''DexedTheme.md'' 
    // in the subdirectory ``~/dexed/Documentation/``    

    REG_COLOUR(TextButton::buttonColourId,Colour(0xFF0FC00F));
    REG_COLOUR(TextButton::textColourOnId, Colours::white);
    REG_COLOUR(TextButton::textColourOffId, Colours::white);
    REG_COLOUR(Slider::rotarySliderOutlineColourId,Colour(0xFF0FC00F));
    REG_COLOUR(Slider::rotarySliderFillColourId,Colour(0xFFFFFFFF));
    REG_COLOUR(AlertWindow::backgroundColourId,lightBackground);
    REG_COLOUR(AlertWindow::textColourId, Colours::white);
    REG_COLOUR(TextEditor::backgroundColourId,ctrlBackground);
    REG_COLOUR(TextEditor::textColourId, Colours::white);
    REG_COLOUR(TextEditor::highlightColourId, fillColour);
    REG_COLOUR(TextEditor::outlineColourId, Colours::transparentBlack);
    REG_COLOUR(ComboBox::backgroundColourId, ctrlBackground);
    REG_COLOUR(ComboBox::textColourId, Colours::white);
    REG_COLOUR(ComboBox::buttonColourId, Colours::white);
    REG_COLOUR(PopupMenu::backgroundColourId, background);
    REG_COLOUR(PopupMenu::textColourId, Colours::white);
    REG_COLOUR(PopupMenu::highlightedTextColourId, Colours::white);
    REG_COLOUR(PopupMenu::highlightedBackgroundColourId, fillColour);
    REG_COLOUR(TreeView::backgroundColourId, background);
    REG_COLOUR(DirectoryContentsDisplayComponent::highlightColourId, fillColour);
    REG_COLOUR(DirectoryContentsDisplayComponent::textColourId, Colours::white);
    REG_COLOUR(DialogWindow::backgroundColourId, background);
    REG_COLOUR(ListBox::backgroundColourId, ctrlBackground);

    // Register ``Scrollbar::thumbColourId`` to allow its redefinion in ``DexedTheme.xml``.
    REG_COLOUR(ScrollBar::thumbColourId, background.darker());

    // WARNING! If you modify the images here, please actualize the file ''DexedTheme.md'' 
    // in the subdirectory ``~/dexed/Documentation/``
    imageKnob = ImageCache::getFromMemory(BinaryData::Knob_68x68_png, BinaryData::Knob_68x68_pngSize); // 2x
    imageSwitch = ImageCache::getFromMemory(BinaryData::Switch_96x52_png, BinaryData::Switch_96x52_pngSize); // 2x
    imageSwitchLighted = ImageCache::getFromMemory(BinaryData::SwitchLighted_48x26_png, BinaryData::SwitchLighted_48x26_pngSize);
    imageSwitchOperator = ImageCache::getFromMemory(BinaryData::Switch_64x64_png, BinaryData::Switch_64x64_pngSize); // 2x
    imageButton = ImageCache::getFromMemory(BinaryData::ButtonUnlabeled_50x30_png, BinaryData::ButtonUnlabeled_50x30_pngSize);
    imageSlider = ImageCache::getFromMemory(BinaryData::Slider_52x52_png, BinaryData::Slider_52x52_pngSize); // 2x
    imageScaling = ImageCache::getFromMemory(BinaryData::Scaling_36_26_png, BinaryData::Scaling_36_26_pngSize); // 2x
    imageLight = ImageCache::getFromMemory(BinaryData::Light_28x28_png, BinaryData::Light_28x28_pngSize); // 2x
    imageLFO = ImageCache::getFromMemory(BinaryData::LFO_36_26_png, BinaryData::LFO_36_26_pngSize);
    imageOperator =  ImageCache::getFromMemory(BinaryData::OperatorEditor_574x436_png, BinaryData::OperatorEditor_574x436_pngSize); // 2x
    imageGlobal = ImageCache::getFromMemory (BinaryData::GlobalEditor_1728x288_png, BinaryData::GlobalEditor_1728x288_pngSize); // 2x

    //---
    // load and parse the file ``DexedTheme.xml``
    //---

    File dexedTheme = DexedAudioProcessor::dexedAppDir.getChildFile("DexedTheme.xml");

    if ( ! dexedTheme.existsAsFile() ) {
        TRACE("file \"%s\" does not exists", dexedTheme.getFullPathName().toRawUTF8());
        return;
    }

    std::unique_ptr<XmlElement> root = XmlDocument::parse(dexedTheme);
    if ( root == NULL ) {
        TRACE("ERROR: XmlDocument::parse(): failed");
        return;
    }

    //--- 
    // Get custom ARGB color codes specified by the
    // ``colour id`` - ``value`` pairs in ``DexedTheme.xml`` file.
    //---

    //forEachXmlChildElementWithTagName(*root, colour, "colour") { // deprecated!
    for (XmlElement* colour = root->getFirstChildElement(); colour != nullptr; colour = colour->getNextElement()) {
        if (colour->hasTagName("colour")) {
            String name = colour->getStringAttribute("id", "");
            if ( name == "" )
                continue;
            String value = colour->getStringAttribute("value", "");
            if ( value == "" )
                continue;
            if ( value.length() < 8 ) {
                TRACE("ERROR: illegal value=\"%s\" at color id=\"%s\"; skipped", value.toRawUTF8(), name.toRawUTF8());
                continue;
            }
            //int conv = strtol(value.toRawUTF8(), NULL, 16); // as alpha (MSB) could be above 0x7F, hence ``strtol()`` is inappropiate to convert values exceeding ``0x7FFFFFFF`` 
            char* endptr = NULL;
            uint64_t conv = strtoull(value.toRawUTF8(), &endptr, 16);
            //TRACE("color id=\"%s\" value=\"%s\": conv=0x%" PRIx64 "", name.toRawUTF8(), value.toRawUTF8(), conv);
            if (endptr != nullptr && *endptr != '\0') {
                TRACE("ERROR: illegal char #%d in value=\"%s\" at color id=\"%s\"; skipped", (int)(*endptr), value.toRawUTF8(), name.toRawUTF8());
                continue;
            }
            if (conv > 0xFFFFFFFFULL) {
                TRACE("ERROR: value 0x%" PRIx64 " exceeded the limit at color id=\"%s\"; skipped", conv, name.toRawUTF8());
                continue;
            }
            if ( colourMap.contains(name) ) {
                setColour(colourMap[name], Colour((uint32_t)conv));
            } else {
                if ( name == "Dexed::backgroundId" ) {
                    background = Colour((uint32_t)conv);
                    continue;
                }
                else if ( name == "Dexed::fillColourId" ) {
                    fillColour = Colour((uint32_t)conv);
                    continue;
                }
                TRACE("ERROR: color id=\"%s\" not found in colourMap; skipped.", name.toRawUTF8());
            }
        }        
    }

    //---
    // Get the custom images specified by the 
    // ``image`` - ``path`` pairs in the "Dexed.xml" file.
    //---

    //forEachXmlChildElementWithTagName(*root, image, "image") { // deprecated!
    for (XmlElement* image = root->getFirstChildElement(); image != nullptr; image = image->getNextElement()) {
        if (image->hasTagName("image")) {
            String name = image->getStringAttribute("id", "");
            String path = image->getStringAttribute("path", "");
            //TRACE("image id=\'%s\' path=\'%s\'", name.toRawUTF8(), path.toRawUTF8());
            if (name == /*"Knob_34x34.png"*/"Knob_68x68.png") { // 2x                
                //imageKnob = findImage(path); // if the new image was not loaded successfully, ``findImage()`` returns ``nullptr``, so the existing ``imageKnob`` is lost
                replaceImage(path, imageKnob);
                continue;
            }
            if (name == /*"Switch_48x26.png"*/ "Switch_96x52.png") { // 2x
                //imageSwitch = findImage(path);
                replaceImage(path, imageSwitch);
                continue;
            }
            if (name == "SwitchLighted_48x26.png") {
                //imageSwitchLighted = findImage(path);
                replaceImage(path, imageSwitchLighted);
                continue;
            }
            if (name == /*"Switch_32x64.png"*/ "Switch_64x64.png") { // 2x
                //imageSwitchOperator = findImage(path);
                replaceImage(path, imageSwitchOperator);
                continue;
            }
            if (name == "ButtonUnlabeled_50x30.png") {
                //imageButton = findImage(path);
                replaceImage(path, imageButton);
                continue;
            }
            if (name == /*"Slider_26x26.png"*/ "Slider_52x52.png") { // 2x
                //imageSlider = findImage(path);
                replaceImage(path, imageSlider);
                continue;
            }
            if (name == "Scaling_36_26.png") {
                //imageScaling = findImage(path);
                replaceImage(path, imageScaling);
                continue;
            }
            if (name == /*"Light_14x14.png"*/ "Light_28x28.png") { // 2x
                //imageLight = findImage(path);
                replaceImage(path, imageLight);
                continue;
            }
            if (name == "LFO_36_26.png") {
                //imageLFO = findImage(path);
                replaceImage(path, imageLFO);
                continue;
            }
            if (name == /*"OperatorEditor_287x218.png"*/ "OperatorEditor_574x436_png") { // 2x
                //imageOperator = findImage(path);
                replaceImage(path, imageOperator);
                continue;
            }
            if (name == /*"GlobalEditor_864x144.png"*/ "GlobalEditor_1728x288_png") { // 2x
                //imageGlobal = findImage(path);
                replaceImage(path, imageGlobal);
                continue;
            }
            TRACE("ERROR: unknown image id=\"%s\"; skipped", name.toRawUTF8());
        }        
    }
}

Typeface::Ptr DXLookNFeel::getTypefaceForFont(const Font &font) {
    if (font.getTypefaceName() == Font::getDefaultSansSerifFontName())
        return Typeface::createSystemTypefaceFor(BinaryData::NotoSansRegular_ttf, BinaryData::NotoSansRegular_ttfSize);

    return LookAndFeel_V4::getTypefaceForFont(font);
}

void DXLookNFeel::drawRotarySlider(Graphics& g, int x, int y, int width, int height, float sliderPosProportional,
                                   float rotaryStartAngle, float rotaryEndAngle, Slider& slider)
{
    const float fullRadius = jmin(width * 0.5f, height * 0.5f);
    const float radius = fullRadius * 0.61f;
    const float centreX = x + width * 0.5f;
    const float centreY = y + height * 0.50f;

    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // 1. Scala graduata serigrafata sul pannello intorno alla manopola (stile synth anni '80)
    const int scaleTicks = 11;
    for (int i = 0; i < scaleTicks; ++i)
    {
        float fract = (float)i / (float)(scaleTicks - 1);
        float tickAngle = rotaryStartAngle + fract * (rotaryEndAngle - rotaryStartAngle);
        bool isMajor = (i == 0 || i == 5 || i == 10);
        float rIn = radius + 2.0f;
        float rOut = radius + (isMajor ? 5.2f : 3.6f);

        g.setColour(isMajor ? Colour(0xffd0d5dd).withAlpha(0.75f) : Colour(0xff9aa0a8).withAlpha(0.45f));
        g.drawLine(centreX + std::sin(tickAngle) * rIn,
                   centreY - std::cos(tickAngle) * rIn,
                   centreX + std::sin(tickAngle) * rOut,
                   centreY - std::cos(tickAngle) * rOut, isMajor ? 1.2f : 0.9f);
    }

    // 2. Ombra morbida direzionale proiettata sullo chassis (luce dall'alto a sinistra)
    g.setColour(Colours::black.withAlpha(0.75f));
    g.fillEllipse(centreX - radius + 1.8f, centreY - radius + 2.8f, radius * 2.0f, radius * 2.0f);

    // 3. Base svasata (gonna) in resina fenolica nera lucidata
    ColourGradient skirtGrad(Colour(0xff383b40), centreX - radius * 0.7f, centreY - radius * 0.7f,
                             Colour(0xff0b0c0e), centreX + radius * 0.8f, centreY + radius * 0.8f, false);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(centreX - radius, centreY - radius, radius * 2.0f, radius * 2.0f);

    // Riflesso speculare netto sul bordo inferiore-destro e superiore-sinistro della base
    g.setColour(Colours::white.withAlpha(0.18f));
    g.drawEllipse(centreX - radius + 0.5f, centreY - radius + 0.5f, (radius - 0.5f) * 2.0f, (radius - 0.5f) * 2.0f, 0.8f);

    // 4. Scanalature (flutes) scolpite sul cilindro della manopola
    float topR = radius * 0.74f;
    const int numFlutes = 18;
    for (int i = 0; i < numFlutes; ++i)
    {
        float fAngle = angle + (i * MathConstants<float>::twoPi / numFlutes);
        float x1 = centreX + std::sin(fAngle) * topR;
        float y1 = centreY - std::cos(fAngle) * topR;
        float x2 = centreX + std::sin(fAngle) * (radius * 0.96f);
        float y2 = centreY - std::cos(fAngle) * (radius * 0.96f);

        g.setColour(Colours::black.withAlpha(0.55f));
        g.drawLine(x1, y1, x2, y2, 1.3f);
    }

    // 5. Disco superiore con smussatura metallica incisa
    ColourGradient topGrad(Colour(0xff2c2f34), centreX - topR * 0.6f, centreY - topR * 0.6f,
                           Colour(0xff131518), centreX + topR * 0.7f, centreY + topR * 0.7f, false);
    g.setGradientFill(topGrad);
    g.fillEllipse(centreX - topR, centreY - topR, topR * 2.0f, topR * 2.0f);

    // Anello metallico tornito sul bordo superiore
    g.setColour(Colour(0xff8e96a0).withAlpha(0.45f));
    g.drawEllipse(centreX - topR, centreY - topR, topR * 2.0f, topR * 2.0f, 0.9f);

    // 6. Tacca indicatrice bianca incisa ad alto contrasto (stile Yamaha DX / Roland)
    Path pointer;
    float pWidth = 1.8f;
    float pStart = topR * 0.22f;
    float pEnd = radius * 0.94f;
    pointer.addRoundedRectangle(-pWidth * 0.5f, -pEnd, pWidth, pEnd - pStart, 0.6f);
    pointer.applyTransform(AffineTransform::rotation(angle).translated(centreX, centreY));

    // Solco scuro sotto la vernice bianca per dare profondità
    g.setColour(Colours::black.withAlpha(0.8f));
    g.strokePath(pointer, PathStrokeType(2.2f));
    g.setColour(Colour(0xfff4f6f8));
    g.fillPath(pointer);
}


void DXLookNFeel::drawToggleButton(Graphics& g, ToggleButton& button, bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(2.0f);
    bool isOn = button.getToggleState();

    // Alloggiamento incassato
    g.setColour(Colour(0xff101113));
    g.fillRoundedRectangle(bounds, 3.0f);

    // Corpo dell'interruttore con gradiente 3D
    ColourGradient switchGrad(isOn ? Colour(0xff3a3e44) : Colour(0xff25282c), 0, bounds.getY(),
                              Colour(0xff141619), 0, bounds.getBottom(), false);
    g.setGradientFill(switchGrad);
    g.fillRoundedRectangle(bounds.reduced(1.0f), 2.5f);

    // Riflesso superiore
    g.setColour(Colours::white.withAlpha(isMouseOverButton ? 0.25f : 0.12f));
    g.drawRoundedRectangle(bounds.reduced(1.0f), 2.5f, 1.0f);

    // LED rettangolare stile Yamaha DX7 / Roland anni '80
    float ledW = 10.0f;
    float ledH = 4.5f;
    Rectangle<float> ledRect(bounds.getCentreX() - ledW * 0.5f, bounds.getCentreY() - ledH * 0.5f, ledW, ledH);

    if (isOn)
    {
        // Effetto Glow LED acceso (Verde Fosforo / Rosso Rubino)
        auto lb = dynamic_cast<LightedToggleButton*>(&button);
        Colour ledCol = lb ? Colour(0xff00ff66) : Colour(0xffff2a2a);

        g.setColour(ledCol.withAlpha(0.35f));
        g.fillRoundedRectangle(ledRect.expanded(3.0f), 3.0f);
        g.setColour(ledCol);
        g.fillRoundedRectangle(ledRect, 1.5f);
        g.setColour(Colours::white.withAlpha(0.7f));
        g.fillRoundedRectangle(ledRect.reduced(1.5f, 1.2f), 1.0f);
    }
    else
    {
        // LED spento in plastica scura traslucida
        g.setColour(Colour(0xff381818));
        g.fillRoundedRectangle(ledRect, 1.5f);
    }
}

void DXLookNFeel::drawButtonBackground(Graphics &g, Button &button, const Colour& backgroundColour, bool isMouseOverButton, bool isButtonDown) {
    // Tasti a membrana piatta compatti stile Yamaha DX7 (Freccia 3)
    auto bounds = button.getLocalBounds().toFloat().reduced(3.5f, 4.0f);
    float offset = isButtonDown ? 1.0f : 0.0f;

    // Alloggiamento incassato sullo chassis
    g.setColour(Colour(0xff090a0d));
    g.fillRoundedRectangle(bounds.expanded(1.2f), 3.0f);

    auto btnRect = bounds.translated(offset, offset);

    // Colori iconici DX7: Turchese per CART/INIT, Violetta/Malva per PARM/STORE
    String txt = button.getButtonText().toUpperCase();
    Colour baseCol = Colour(0xff007a78); // Verde acqua / Turchese DX7
    if (txt.contains("PARM") || txt.contains("STORE"))
        baseCol = Colour(0xff6b3e75);    // Violetta / Malva DX7
    else if (txt.contains("OPT"))
        baseCol = Colour(0xff2c313a);    // Antracite per Options

    if (isMouseOverButton) baseCol = baseCol.brighter(0.16f);
    if (isButtonDown) baseCol = baseCol.darker(0.18f);

    ColourGradient grad(baseCol.brighter(0.18f), 0, btnRect.getY(),
                        baseCol.darker(0.28f), 0, btnRect.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(btnRect, 2.5f);

    // Riflesso lucido (gloss) sulla membrana plastica
    g.setColour(Colours::white.withAlpha(0.14f));
    g.fillRoundedRectangle(btnRect.getX() + 1.0f, btnRect.getY() + 1.0f, btnRect.getWidth() - 2.0f, btnRect.getHeight() * 0.42f, 1.5f);

    // Bordo incassato nitido
    g.setColour(Colours::white.withAlpha(isButtonDown ? 0.12f : 0.30f));
    g.drawRoundedRectangle(btnRect, 2.5f, 0.9f);
}

void DXLookNFeel::drawLinearSlider(Graphics& g, int x, int y, int width, int height,
                                   float sliderPos, float minSliderPos, float maxSliderPos,
                                   const Slider::SliderStyle style, Slider& slider)
{
    // Binario sottile incassato per Rate Scaling (Freccia 2)
    float trackH = 4.0f;
    float trackY = y + height * 0.5f - trackH * 0.5f;
    g.setColour(Colour(0xff07080a));
    g.fillRoundedRectangle((float)x + 3.0f, trackY, (float)width - 6.0f, trackH, 1.5f);
    g.setColour(Colours::white.withAlpha(0.14f));
    g.drawLine((float)x + 3.0f, trackY + trackH, (float)x + width - 3.0f, trackY + trackH, 0.8f);

    // Cursore compatto in alluminio tornito (ridotto per non toccare le manopole)
    float thumbW = 9.0f;
    float thumbH = 14.0f;
    float thumbX = jlimit((float)x + 2.0f, (float)(x + width - thumbW - 2.0f), sliderPos - thumbW * 0.5f);
    float thumbY = y + height * 0.5f - thumbH * 0.5f;
    Rectangle<float> thumb(thumbX, thumbY, thumbW, thumbH);

    // Ombra cursore
    g.setColour(Colours::black.withAlpha(0.75f));
    g.fillRoundedRectangle(thumb.translated(1.5f, 1.8f), 1.5f);

    // Corpo cursore
    ColourGradient faderGrad(Colour(0xff686e78), thumb.getX(), thumb.getY(),
                             Colour(0xff1e2126), thumb.getRight(), thumb.getBottom(), false);
    g.setGradientFill(faderGrad);
    g.fillRoundedRectangle(thumb, 1.5f);

    g.setColour(Colours::white.withAlpha(0.32f));
    g.drawRoundedRectangle(thumb, 1.5f, 0.8f);

    // Tacca centrale luminosa
    g.setColour(Colour(0xffffb733));
    g.fillRect(thumb.getCentreX() - 0.8f, thumb.getY() + 2.0f, 1.6f, thumb.getHeight() - 4.0f);
}


void DXLookNFeel::positionComboBoxText(ComboBox& box, Label& label) {
    ComboBox *src = &box;

    // I'm not proud of this one, but really... it must be another way to do this....
    ComboBoxImage* img = dynamic_cast<ComboBoxImage*>(src);
    if( img != 0 ) {
        return;
    }

    LookAndFeel_V4::positionComboBoxText(box, label);
}

Colour DXLookNFeel::fillColour = Colour(77,159,151);
Colour DXLookNFeel::lightBackground = Colour(78,72,63);
Colour DXLookNFeel::background = Colour(60,50,47);
Colour DXLookNFeel::roundBackground = Colour(58,52,48);

