#include "ReaderToolbar.h"

#include "EvaLookAndFeel.h"
#include "SettingsPanel.h"
#include "reader/EvaColours.h"

namespace fus::reader
{

//==============================================================================
ReaderToolbar::ReaderToolbar (ReaderController& controller)
    : ctrl_ (controller)
{
    auto fillItems = [] (juce::ComboBox& box, const juce::StringArray& names)
    {
        for (int i = 0; i < names.size(); ++i)
            box.addItem (names[i], i + 1);   // ComboBox 的 itemId 从 1 开始
    };

    fillItems (modeBox_, pageTurnModeNames());
    rebuildDirectionBox();   // 条目随当前翻页模式而定，不能一次性填充

    modeBox_.onChange = [this]
    {
        ctrl_.setPageTurnMode ((PageTurnMode) (modeBox_.getSelectedId() - 1));
        // 模式切换会改变“方向”下拉的内容，由 syncFromSettings() 统一重建。
    };
    directionBox_.onChange = [this]
    {
        const int id = directionBox_.getSelectedId();
        if (isScrollMode())
        {
            const int idx = juce::jlimit (0, kScrollDirectionCount - 1, id - 1);
            ctrl_.setReadingDirection (kScrollDirectionOrder[idx]);
        }
        else
        {
            ctrl_.setReadingDirection (id == 2 ? ReadingDirection::rightToLeft
                                               : ReadingDirection::leftToRight);
        }
    };

    openButton_.onClick     = [this] { if (onRequestOpenFile) onRequestOpenFile(); };
    fullButton_.onClick     = [this] { if (onRequestFullscreen) onRequestFullscreen(); };
    settingsButton_.onClick = [this] { toggleSettingsPanel(); };

    addAndMakeVisible (openButton_);
    addAndMakeVisible (settingsButton_);
    addAndMakeVisible (modeBox_);
    addAndMakeVisible (directionBox_);
    addAndMakeVisible (fullButton_);

    ctrl_.addChangeListener (this);
    syncFromSettings();
}

ReaderToolbar::~ReaderToolbar()
{
    ctrl_.removeChangeListener (this);
}

//==============================================================================
bool ReaderToolbar::isScrollMode() const
{
    return ctrl_.getSettings().mode == PageTurnMode::verticalScroll;
}

int ReaderToolbar::directionItemId() const
{
    const auto& s = ctrl_.getSettings();

    if (isScrollMode())
    {
        for (int i = 0; i < kScrollDirectionCount; ++i)
            if (kScrollDirectionOrder[i] == s.direction)
                return i + 1;
        return 1;   // 兜底：上→下
    }

    return (s.direction == ReadingDirection::rightToLeft) ? 2 : 1;
}

void ReaderToolbar::rebuildDirectionBox()
{
    directionBox_.clear (juce::dontSendNotification);

    if (isScrollMode())
    {
        const auto names = scrollDirectionNames();
        for (int i = 0; i < kScrollDirectionCount; ++i)
            directionBox_.addItem (names[i], i + 1);
    }
    else
    {
        const auto names = readingDirectionNames();
        for (int i = 0; i < names.size(); ++i)
            directionBox_.addItem (names[i], i + 1);
    }

    directionBox_.setSelectedId (directionItemId(), juce::dontSendNotification);
}

//==============================================================================
void ReaderToolbar::syncFromSettings()
{
    const auto& s = ctrl_.getSettings();

    // 方向下拉条目随模式变化（滚动 3 项 / 其余 2 项），条目数不符时重建。
    const int wantedItems = isScrollMode() ? kScrollDirectionCount : 2;
    if (directionBox_.getNumItems() != wantedItems)
        rebuildDirectionBox();

    modeBox_.setSelectedId ((int) s.mode + 1,       juce::dontSendNotification);
    directionBox_.setSelectedId (directionItemId(), juce::dontSendNotification);
}

void ReaderToolbar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    syncFromSettings();
    repaint();   // 主题等变化时重绘工具栏背景 / 分割线
}

//==============================================================================
void ReaderToolbar::toggleSettingsPanel()
{
    if (settingsPanel_ == nullptr)
    {
        settingsPanel_ = std::make_unique<SettingsPanel> (ctrl_);
        if (auto* parent = getParentComponent())
            parent->addAndMakeVisible (settingsPanel_.get());
    }

    const bool show = ! settingsPanel_->isVisible();
    settingsPanel_->setVisible (show);
    if (show)
        positionSettingsPanel();
}

void ReaderToolbar::positionSettingsPanel()
{
    if (settingsPanel_ == nullptr || ! settingsPanel_->isVisible())
        return;

    // 工具条左下方（x=0）向下展开，避免越出插件窗口。
    settingsPanel_->setBounds (getX(), getBottom(),
                               settingsPanel_->getWidth(), settingsPanel_->getHeight());
}

//==============================================================================
void ReaderToolbar::paint (juce::Graphics& g)
{
    const auto& theme = colours::themeFor (ctrl_.getSettings().theme);
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme.panel);
    g.fillRect (bounds);
    g.setColour (theme.accentSecondary.withAlpha (0.5f));
    g.fillRect (bounds.removeFromBottom (2.0f));   // 底部强调色分割线
}

void ReaderToolbar::resized()
{
    auto area = getLocalBounds().reduced (6, 5);

    auto take = [&area] (juce::Component& c, int w)
    {
        c.setBounds (area.removeFromLeft (w));
        area.removeFromLeft (5);
    };

    take (openButton_,     52);
    take (settingsButton_, 52);
    take (modeBox_,        92);
    take (directionBox_,   84);

    fullButton_.setBounds (area.removeFromRight (58));

    if (settingsPanel_ != nullptr && settingsPanel_->isVisible())
        positionSettingsPanel();
}

} // namespace fus::reader
