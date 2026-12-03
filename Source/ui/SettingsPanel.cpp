#include "SettingsPanel.h"

#include "EvaLookAndFeel.h"
#include "reader/EvaColours.h"

namespace fus::reader
{

namespace
{
constexpr int kPanelWidth  = 300;
constexpr int kLabelWidth  = 48;
constexpr int kRowHeight   = 30;
constexpr int kPadding     = 12;
constexpr int kRowGap      = 8;
constexpr int kPanelHeight = kPadding * 2 + kRowHeight * 6 + kRowGap * 5;   // 244

constexpr float kFontSizeOptions[]    = { 12.0f, 16.0f, 20.0f, 24.0f, 28.0f, 32.0f, 36.0f, 40.0f, 44.0f, 48.0f, 52.0f, 56.0f };
constexpr float kLineSpacingOptions[] = { 0.5f, 1.0f, 1.5f, 2.0f };
constexpr int   kFontSizeOptionCount    = 12;
constexpr int   kLineSpacingOptionCount = 4;

const char* const kFontSizeLabels[]    = { "12", "16", "20", "24", "28", "32", "36", "40", "44", "48", "52", "56" };
const char* const kLineSpacingLabels[] = { "0.5", "1", "1.5", "2" };
}

//==============================================================================
SettingsPanel::SettingsPanel (ReaderController& controller)
    : ctrl_ (controller)
{
    auto fillItems = [] (juce::ComboBox& box, const juce::StringArray& names)
    {
        for (int i = 0; i < names.size(); ++i)
            box.addItem (names[i], i + 1);
    };

    fillItems (fitBox_,   fitModeNames());
    fillItems (themeBox_, colourThemeNames());

    fitBox_.onChange = [this] { ctrl_.setFitMode ((FitMode) (fitBox_.getSelectedId() - 1)); };
    themeBox_.onChange = [this] { ctrl_.setTheme ((ColourTheme) (themeBox_.getSelectedId() - 1)); };

    brightnessSlider_.setSliderStyle (juce::Slider::LinearHorizontal);
    brightnessSlider_.setRange (kMinBrightness, kMaxBrightness, 0.01);
    brightnessSlider_.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 52, 20);
    brightnessSlider_.onValueChange = [this] { ctrl_.setBrightness ((float) brightnessSlider_.getValue()); };

    zoomSlider_.setSliderStyle (juce::Slider::LinearHorizontal);
    zoomSlider_.setRange (kMinZoom, kMaxZoom, 0.01);
    zoomSlider_.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 52, 20);
    zoomSlider_.onValueChange = [this] { ctrl_.setZoom ((float) zoomSlider_.getValue()); };

    for (int i = 0; i < kFontSizeOptionCount; ++i)
        fontSizeBox_.addItem (kFontSizeLabels[i], i + 1);
    fontSizeBox_.onChange = [this]
    {
        auto s = ctrl_.getSettings().textStyle;
        s.fontSize = kFontSizeOptions[fontSizeBox_.getSelectedId() - 1];
        ctrl_.setTextStyle (s);
    };

    for (int i = 0; i < kLineSpacingOptionCount; ++i)
        lineSpacingBox_.addItem (kLineSpacingLabels[i], i + 1);
    lineSpacingBox_.onChange = [this]
    {
        auto s = ctrl_.getSettings().textStyle;
        s.lineSpacing = kLineSpacingOptions[lineSpacingBox_.getSelectedId() - 1];
        ctrl_.setTextStyle (s);
    };

    numbersToggle_.onClick = [this]
    {
        auto s = ctrl_.getSettings();
        s.showPageNumbers = numbersToggle_.getToggleState();
        ctrl_.setSettings (s);
    };

    scrollbarToggle_.onClick = [this]
    {
        ctrl_.setShowScrollbar (scrollbarToggle_.getToggleState());
    };

    auto makeLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (EvaLookAndFeel::evaFont (13.0f));
        label.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);
    };

    makeLabel (fitLabel_,        juce::String::fromUTF8 ("适配"));
    makeLabel (themeLabel_,      juce::String::fromUTF8 ("配色"));
    makeLabel (brightnessLabel_, juce::String::fromUTF8 ("亮度"));
    makeLabel (zoomLabel_,       juce::String::fromUTF8 ("缩放"));
    makeLabel (fontSizeLabel_,   juce::String::fromUTF8 ("字号"));
    makeLabel (lineSpacingLabel_,juce::String::fromUTF8 ("行距"));

    addAndMakeVisible (fitBox_);
    addAndMakeVisible (themeBox_);
    addAndMakeVisible (brightnessSlider_);
    addAndMakeVisible (zoomSlider_);
    addAndMakeVisible (fontSizeBox_);
    addAndMakeVisible (lineSpacingBox_);
    addAndMakeVisible (numbersToggle_);
    addAndMakeVisible (scrollbarToggle_);

    ctrl_.addChangeListener (this);
    syncFromSettings();

    setSize (kPanelWidth, kPanelHeight);
}

SettingsPanel::~SettingsPanel()
{
    ctrl_.removeChangeListener (this);
}

//==============================================================================
void SettingsPanel::syncFromSettings()
{
    const auto& s = ctrl_.getSettings();
    const auto& theme = colours::themeFor (s.theme);

    // 连续滚动模式不使用 FitMode，禁用“适配”下拉。
    fitBox_.setEnabled (s.mode != PageTurnMode::verticalScroll);
    fitBox_.setSelectedId        ((int) s.fit + 1,        juce::dontSendNotification);
    themeBox_.setSelectedId      ((int) s.theme + 1,      juce::dontSendNotification);
    brightnessSlider_.setValue   ((double) s.brightness,  juce::dontSendNotification);
    zoomSlider_.setValue         ((double) s.zoom,        juce::dontSendNotification);
    int fsId = 1;
    for (int i = 0; i < kFontSizeOptionCount; ++i)
        if (kFontSizeOptions[i] == s.textStyle.fontSize) { fsId = i + 1; break; }
    fontSizeBox_.setSelectedId (fsId, juce::dontSendNotification);

    int lsId = 1;
    for (int i = 0; i < kLineSpacingOptionCount; ++i)
        if (kLineSpacingOptions[i] == s.textStyle.lineSpacing) { lsId = i + 1; break; }
    lineSpacingBox_.setSelectedId (lsId, juce::dontSendNotification);

    numbersToggle_.setToggleState (s.showPageNumbers,     juce::dontSendNotification);
    scrollbarToggle_.setToggleState (s.showScrollbar,     juce::dontSendNotification);

    const auto dim = theme.textDim;
    fitLabel_.setColour        (juce::Label::textColourId, dim);
    themeLabel_.setColour      (juce::Label::textColourId, dim);
    brightnessLabel_.setColour (juce::Label::textColourId, dim);
    zoomLabel_.setColour       (juce::Label::textColourId, dim);
    fontSizeLabel_.setColour   (juce::Label::textColourId, dim);
    lineSpacingLabel_.setColour(juce::Label::textColourId, dim);

    updateZoomAvailability();
}

void SettingsPanel::updateZoomAvailability()
{
    const auto& s = ctrl_.getSettings();
    const bool locked = (s.fit == FitMode::fitWidth || s.fit == FitMode::fitHeight);

    zoomSlider_.setEnabled (! locked);
    if (locked)
        zoomSlider_.setValue (1.0, juce::dontSendNotification);
}

void SettingsPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    syncFromSettings();
    repaint();
}

//==============================================================================
void SettingsPanel::paint (juce::Graphics& g)
{
    const auto& theme = colours::themeFor (ctrl_.getSettings().theme);
    g.fillAll (theme.panel);
    g.setColour (theme.outline);
    g.drawRect (getLocalBounds().toFloat().reduced (0.5f), 1.0f);
}

void SettingsPanel::resized()
{
    auto area = getLocalBounds().reduced (kPadding);

    auto layoutRow = [&] (juce::Component& label, juce::Component& control)
    {
        auto row = area.removeFromTop (kRowHeight);
        label.setBounds (row.removeFromLeft (kLabelWidth));
        control.setBounds (row);
        area.removeFromTop (kRowGap);
    };

    layoutRow (fitLabel_,        fitBox_);
    layoutRow (themeLabel_,      themeBox_);
    layoutRow (brightnessLabel_, brightnessSlider_);
    layoutRow (zoomLabel_,       zoomSlider_);

    // 字号 + 行距 合并为一行。
    {
        auto row = area.removeFromTop (kRowHeight);
        fontSizeLabel_.setBounds (row.removeFromLeft (kLabelWidth));
        fontSizeBox_.setBounds (row.removeFromLeft (64));
        row.removeFromLeft (8);
        lineSpacingLabel_.setBounds (row.removeFromLeft (kLabelWidth));
        lineSpacingBox_.setBounds (row);
        area.removeFromTop (kRowGap);
    }

    auto toggleRow = area.removeFromTop (kRowHeight);
    numbersToggle_.setBounds (toggleRow.removeFromLeft (toggleRow.getWidth() / 2));
    scrollbarToggle_.setBounds (toggleRow);
}

} // namespace fus::reader
