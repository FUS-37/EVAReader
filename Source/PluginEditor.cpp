#include "PluginEditor.h"

#include "reader/DocumentLoader.h"
#include "reader/EvaColours.h"
#include "ui/FullscreenWindow.h"

namespace
{
constexpr int kToolbarHeight = 44;
constexpr int kDefaultWidth  = 1120;
constexpr int kDefaultHeight = 780;
}

//==============================================================================
EvaReaderAudioProcessorEditor::EvaReaderAudioProcessorEditor (EvaReaderAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      toolbar_ (p.getReaderController()),
      canvas_  (p.getReaderController())
{
    // 默认 LookAndFeel 让弹出菜单、独立全屏窗口等也能继承 EVA 配色。
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel_);
    setLookAndFeel (&lookAndFeel_);

    addAndMakeVisible (toolbar_);
    addAndMakeVisible (canvas_);

    toolbar_.onRequestOpenFile   = [this] { openFile(); };
    toolbar_.onRequestFullscreen = [this] { toggleFullscreen(); };
    canvas_.onRequestOpenFile    = [this] { openFile(); };
    canvas_.onRequestFullscreen  = [this] { toggleFullscreen(); };

    setResizable (true, true);
    setResizeLimits (760, 500, 6000, 4000);
    setSize (kDefaultWidth, kDefaultHeight);

    processorRef.getReaderController().addChangeListener (this);
}

EvaReaderAudioProcessorEditor::~EvaReaderAudioProcessorEditor()
{
    processorRef.getReaderController().removeChangeListener (this);
    closeFullscreen();
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

//==============================================================================
void EvaReaderAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto theme = processorRef.getReaderController().getSettings().theme;
    if (theme != lastTheme_)
    {
        lastTheme_ = theme;
        lookAndFeel_.applyTheme (fus::reader::colours::themeFor (theme));
        repaint();
    }
}

//==============================================================================
void EvaReaderAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fus::reader::colours::themeFor (
                   processorRef.getReaderController().getSettings().theme).windowBackground);
}

void EvaReaderAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    toolbar_.setBounds (area.removeFromTop (kToolbarHeight));
    canvas_.setBounds (area);
}

//==============================================================================
void EvaReaderAudioProcessorEditor::openFile()
{
    fileChooser_ = std::make_unique<juce::FileChooser> (
        juce::String::fromUTF8 ("打开漫画 / PDF / EPUB"),
        juce::File::getSpecialLocation (juce::File::userHomeDirectory),
        fus::reader::DocumentLoader::getOpenWildcard());

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles;

    juce::Component::SafePointer<EvaReaderAudioProcessorEditor> safe (this);

    fileChooser_->launchAsync (flags, [safe] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;

        const auto file = chooser.getResult();
        if (! file.existsAsFile())
            return;

        juce::String error;
        if (! safe->processorRef.getReaderController().openFile (file, error))
            juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                         juce::String::fromUTF8 ("无法打开文件"),
                                                         error);
        else
            safe->canvas_.resetView();   // 新文档从第一页、无平移开始
    });
}

//==============================================================================
void EvaReaderAudioProcessorEditor::toggleFullscreen()
{
    if (fullscreenWindow_ != nullptr)
    {
        closeFullscreen();
        return;
    }

    auto& ctrl = processorRef.getReaderController();   // 必须是可写引用：FullscreenWindow 构造要求 ReaderController&
    auto* window = new fus::reader::FullscreenWindow (ctrl, ctrl.getDocumentTitle());

    juce::Component::SafePointer<EvaReaderAudioProcessorEditor> safe (this);

    window->onClose = [safe]
    {
        if (safe != nullptr)
            juce::MessageManager::callAsync ([safe]
            {
                if (safe != nullptr)
                    safe->closeFullscreen();
            });
    };
    window->onRequestOpenFile = [safe]
    {
        if (safe != nullptr)
            safe->openFile();
    };

    fullscreenWindow_.reset (window);
}

void EvaReaderAudioProcessorEditor::closeFullscreen()
{
    fullscreenWindow_.reset();
}
