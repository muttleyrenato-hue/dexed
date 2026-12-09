#include "EnvDisplay.h"
#include "../DXLookNFeel.h"
#include "parameter/Model.h"
#include "msfa/pitchenv.h"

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
    0.00300 ,0.00300 ,0.00300
};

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

static float EG_rate_decay_percent[128] = {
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
    1.00000 ,1.00000 ,1.00000

};

static float EG_rate_rise_percent[128] = {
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
    1.00000 ,1.00000 ,1.00000
};

static double getDuration(int p_rate, int p_level_l, int p_level_r) {
    float *duration_table=(p_level_r>p_level_l) ? EG_rate_rise_duration : EG_rate_decay_duration;
    double duration=duration_table[p_rate];

    float* percent_table =(p_level_r>p_level_l) ? EG_rate_rise_percent  : EG_rate_decay_percent;
duration *= fabs(percent_table[p_level_r]-percent_table[p_level_l]);
return duration;
}
double getEnvDuration(int p_rate, int p_level_l, int p_level_r) {
return getDuration(p_rate, p_level_l, p_level_r);
}

EnvDisplay::EnvDisplay(DexedApvts &apvts, int op) {
    for (int i=0; i<4; i++) {
        rates[i].referTo(apvts, IDs::egRate.op(op).idx(i).name);
        levels[i].referTo(apvts, IDs::egLevel.op(op).idx(i).name);
    }
}

static void drawVintageLedScreenBackground(Graphics& g, float w, float h)
{
    // Vetro scuro fosfori VFD anni '80
    ColourGradient glassGrad(Colour(0xff07130d), 0.0f, 0.0f,
                             Colour(0xff030805), 0.0f, h, false);
    g.setGradientFill(glassGrad);
    g.fillRoundedRectangle(0.0f, 0.0f, w, h, 2.0f);

    // Matrice a griglia LED sottile
    g.setColour(Colour(0xff184d30).withAlpha(0.28f));
    for (float gx = 6.0f; gx < w; gx += 6.0f)
        g.drawVerticalLine((int)gx, 1.0f, h - 1.0f);
    for (float gy = 6.0f; gy < h; gy += 6.0f)
        g.drawHorizontalLine((int)gy, 1.0f, w - 1.0f);
}

static void drawVintageLedGlassReflection(Graphics& g, float w, float h)
{
    // Riflesso diagonale lucido sul vetro protettivo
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

void EnvDisplay::paint(Graphics &g) {
    float fw = (float)getWidth();
    float fh = (float)getHeight();
    int h = getHeight();

    drawVintageLedScreenBackground(g, fw, fh);

    double d[4];
    double keyoff = 0.0;
    double release = 0.0;
    d[0] = getDuration(rates[0], levels[3], levels[0]);
    d[1] = getDuration(rates[1], levels[0], levels[1]);
    d[2] = getDuration(rates[2], levels[1], levels[2]);

    double ko = 0.0;
    for(int j=0; j<3; ++j)
        ko += d[j];
    if (ko>keyoff)
        keyoff=ko;

    d[3] = getDuration(rates[3], levels[2], levels[3]);
    if ( d[3]>release ) {
        release = d[3];
    }
    keyoff += 10.0;
    double w = getWidth() / (keyoff + release);

    // Zona di release leggermente più scura
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillRect((float)(keyoff * w), 0.0f, fw - (float)(keyoff * w), fh);
    g.setColour(Colour(0xff39ff14).withAlpha(0.25f));
    g.drawVerticalLine((int)(keyoff * w), 0.0f, fh);

    float x0 = 0.0f;
    float y0 = (float)(h - h / 99.0 * levels[3]);
    float x1 = (float)(d[0] * w);
    float y1 = (float)(h - h / 99.0 * levels[0]);
    float x2 = (float)((d[0] + d[1]) * w);
    float y2 = (float)(h - h / 99.0 * levels[1]);
    float x3 = (float)((d[0] + d[1] + d[2]) * w);
    float y3 = (float)(h - h / 99.0 * levels[2]);
    float x4 = (float)(keyoff * w);
    float y4 = y3;
    float x5 = (float)((d[0] + d[1] + d[2] + keyoff + d[3]) * w);
    float y5 = y0;

    Path linePath;
    linePath.startNewSubPath(x0, y0);
    linePath.lineTo(x1, y1);
    linePath.lineTo(x2, y2);
    linePath.lineTo(x3, y3);
    linePath.lineTo(x4, y4);
    linePath.lineTo(x5, y5);

    Path fillPath(linePath);
    fillPath.lineTo(fw, fh);
    fillPath.lineTo(0.0f, fh);
    fillPath.closeSubPath();

    // Riempimento fosforo verde sfumato
    ColourGradient envGrad(Colour(0xff39ff14).withAlpha(0.32f), 0.0f, 0.0f,
                           Colour(0xff0b3d1e).withAlpha(0.05f), 0.0f, fh, false);
    g.setGradientFill(envGrad);
    g.fillPath(fillPath);

    // Traccia LED luminosa con doppio passaggio (alone + nucleo)
    g.setColour(Colour(0xff39ff14).withAlpha(0.35f));
    g.strokePath(linePath, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(Colour(0xff7dff66));
    g.strokePath(linePath, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));

    // Punto luminoso attivo (cursore fase EG)
    float activeX = x0, activeY = y0;
    if (vPos == 1) { activeX = x1; activeY = y1; }
    else if (vPos == 2) { activeX = x2; activeY = y2; }
    else if (vPos == 3) { activeX = x3; activeY = y3; }
    else if (vPos == 4) { activeX = x4; activeY = y4; }

    g.setColour(Colour(0xff39ff14).withAlpha(0.5f));
    g.fillEllipse(activeX - 4.5f, activeY - 4.5f, 9.0f, 9.0f);
    g.setColour(Colours::white);
    g.fillEllipse(activeX - 2.0f, activeY - 2.0f, 4.0f, 4.0f);

    // Indicatore numerico fase
    g.setColour(Colour(0xff7dff66));
    g.setFont(juce::Font(juce::FontOptions().withHeight(10.5f).withStyle("Bold")));
    String len;
    len << ((int) vPos);
    g.drawText(len, 4, 1, 20, 12, Justification::left, true);

    drawVintageLedGlassReflection(g, fw, fh);
}

PitchEnvDisplay::PitchEnvDisplay(DexedApvts &apvts) {
    for (int i=0; i<4; i++) {
        rates[i].referTo(apvts, IDs::pitchEgRate.idx(i).name);
        levels[i].referTo(apvts, IDs::pitchEgLevel.idx(i).name);
    }
}

void PitchEnvDisplay::paint(Graphics &g) {
    float fw = (float)getWidth();
    float fh = (float)getHeight();

    drawVintageLedScreenBackground(g, fw, fh);

    float dist[4];
    float total = 0;

    int old = pitchenv_tab[levels[3]] + 128;

    for(int i=0;i<4;i++) {
        int nw = pitchenv_tab[levels[i]] + 128;
        dist[i] = ((float)abs(nw - old)) / pitchenv_rate[rates[i]];
        total += dist[i];
        old = nw;
    }

    if ( total < 0.00001 ) {
        dist[0] = dist[1] = dist[2] = dist[3] = 1;
        total = 4;
    }

    float ratio = fw / total;

    juce::Path linePath;
    float x = 0.0f;
    float y = 25.0f - (pitchenv_tab[levels[3]] + 128) / 10.0f;
    linePath.startNewSubPath(0.0f, y);

    float dx = x;
    float dy = y;

    int i;
    for(i=0;i<4;i++) {
        if ( vPos == i ) {
            dx = x;
            dy = y;
        }

        x = dist[i] * ratio + x;
        y = 25.0f - (pitchenv_tab[levels[i]] + 128) / 10.0f;
        linePath.lineTo(x, y);
    }

    if ( vPos == i ) {
        dx = x;
        dy = y;
    }

    juce::Path fillPath(linePath);
    fillPath.lineTo(fw, fh);
    fillPath.lineTo(0.0f, fh);
    fillPath.closeSubPath();

    // Riempimento fosforo ambra/verde per il Pitch EG
    ColourGradient envGrad(Colour(0xffffb733).withAlpha(0.32f), 0.0f, 0.0f,
                           Colour(0xff3d2605).withAlpha(0.05f), 0.0f, fh, false);
    g.setGradientFill(envGrad);
    g.fillPath(fillPath);

    g.setColour(Colour(0xffff9d00).withAlpha(0.35f));
    g.strokePath(linePath, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(Colour(0xffffd166));
    g.strokePath(linePath, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour(Colour(0xffffb733).withAlpha(0.55f));
    g.fillEllipse(dx - 4.5f, dy - 4.5f, 9.0f, 9.0f);
    g.setColour(Colours::white);
    g.fillEllipse(dx - 2.0f, dy - 2.0f, 4.0f, 4.0f);

    drawVintageLedGlassReflection(g, fw, fh);
}

