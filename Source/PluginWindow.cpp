#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

#include <set>

namespace lt
{

namespace
{
    constexpr int barHeight = 28;
    constexpr int minimumWidth = 420;   // room for the learn strip above a small editor

    /** "CC 4A (74)": hex as typed in the pattern ("C 4A vv"), decimal as controllers show it. */
    juce::String describeCC (int cc)    { return "CC " + hex2 (cc) + " (" + juce::String (cc) + ")"; }

    //==============================================================================
    /** The editor's own size constraints, applied to the window minus the strip on top. */
    class OffsetConstrainer  : public juce::ComponentBoundsConstrainer
    {
    public:
        juce::ComponentBoundsConstrainer* inner = nullptr;

        void checkBounds (juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits,
                          bool top, bool left, bool bottom, bool right) override
        {
            if (inner == nullptr)
                return ComponentBoundsConstrainer::checkBounds (bounds, previous, limits, top, left, bottom, right);

            auto editorBounds = bounds.withTrimmedTop (barHeight);
            inner->checkBounds (editorBounds, previous.withTrimmedTop (barHeight), limits, top, left, bottom, right);
            bounds = editorBounds.withTop (editorBounds.getY() - barHeight);
        }
    };

    //==============================================================================
    /**
        A plugin window's content: the MIDI learn strip, and the plugin's own editor below it.

        LEARN: touch a control in the plugin (its parameter-change / gesture notifications tell us
        which one), then move a knob on a MIDI controller - or type the CC in hex - and the two are
        mapped. Learning stays on for the next control until LEARN is clicked again.
        CC MAP lists the plugin's mappings (remove one, or all).
    */
    class PluginWindowContent  : public juce::Component,
                                 private juce::AudioProcessorListener,
                                 private juce::AsyncUpdater,
                                 private juce::ChangeListener
    {
    public:
        PluginWindowContent (te::Plugin& p, TrackerEngine* t)
            : plugin (p), ext (dynamic_cast<te::ExternalPlugin*> (&p)), tracker (t)
        {
            for (auto* b : { &learnButton, &mapButton })
            {
                b->setWantsKeyboardFocus (false);
                addAndMakeVisible (b);
            }

            learnButton.setClickingTogglesState (true);
            learnButton.onClick = [this] { learnButton.getToggleState() ? startLearning() : stopLearning(); };
            mapButton.onClick = [this] { showMappingsMenu(); };

            status.setMinimumHorizontalScale (0.5f);
            addAndMakeVisible (status);

            ccBox.setFont (trackerFont (14.0f));
            ccBox.setJustification (juce::Justification::centred);
            ccBox.setInputRestrictions (2, "0123456789abcdefABCDEF");
            ccBox.onReturnKey = [this] { if (ccBox.getText().isNotEmpty()) assign (ccBox.getText().getHexValue32()); };
            ccBox.onEscapeKey = [this] { stopLearning(); };
            addChildComponent (ccBox);

            const bool canMap = tracker != nullptr && ext != nullptr && ext->getAudioPluginInstance() != nullptr
                                  && tracker->getChannelOf (plugin) >= 0;
            learnButton.setEnabled (canMap);
            mapButton.setEnabled (canMap);

            if (tracker != nullptr)
                tracker->addChangeListener (this);

            updateMapButton();
            updateStatus();
            updateSize();
        }

        ~PluginWindowContent() override
        {
            stopLearning();
            cancelPendingUpdate();

            if (tracker != nullptr)
                tracker->removeChangeListener (this);
        }

        void setEditor (std::unique_ptr<te::Plugin::EditorComponent> newEditor)
        {
            if (editor != nullptr)
                removeChildComponent (editor.get());

            editor = std::move (newEditor);

            if (editor != nullptr)
            {
                editor->setTopLeftPosition (0, barHeight);
                addAndMakeVisible (*editor);
            }

            updateSize();
        }

        te::Plugin::EditorComponent* getEditor() const noexcept    { return editor.get(); }

        void stopLearning()
        {
            if (listenedTo != nullptr)
            {
                // (if the plugin rebuilt its instance meanwhile, the old one - and our listener - are gone)
                if (ext != nullptr && ext->getAudioPluginInstance() == listenedTo)
                    listenedTo->removeListener (this);

                listenedTo = nullptr;
            }

            if (activeLearner == this)
            {
                activeLearner = nullptr;

                if (tracker != nullptr)
                    tracker->onLearnCC = nullptr;
            }

            state = State::off;
            pickedParam = -1;
            message.clear();
            learnButton.setToggleState (false, juce::dontSendNotification);
            updateStatus();
        }

        //==============================================================================
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black);
            drawPanel (g, getLocalBounds().withHeight (barHeight));
        }

        void resized() override
        {
            auto bar = getLocalBounds().withHeight (barHeight).reduced (3);
            learnButton.setBounds (bar.removeFromLeft (70));
            bar.removeFromLeft (6);
            mapButton.setBounds (bar.removeFromRight (112));
            bar.removeFromRight (6);

            if (ccBox.isVisible())
            {
                ccBox.setBounds (bar.removeFromRight (34));
                bar.removeFromRight (4);
            }

            status.setBounds (bar);

            if (editor != nullptr && ! updatingSize)
                editor->setBounds (0, barHeight, getWidth(), std::max (0, getHeight() - barHeight));
        }

        void childBoundsChanged (juce::Component* child) override
        {
            if (child == editor.get())
                updateSize();
        }

    private:
        enum class State { off, waitingForControl, waitingForCC };

        te::Plugin& plugin;
        te::ExternalPlugin* ext;
        TrackerEngine* tracker;
        std::unique_ptr<te::Plugin::EditorComponent> editor;

        juce::TextButton learnButton { "LEARN" }, mapButton { "CC MAP" };
        juce::Label status;
        juce::TextEditor ccBox;
        bool updatingSize = false;

        State state = State::off;
        int pickedParam = -1;
        juce::String message;            // the last result: a new mapping or an error
        bool messageIsError = false;
        juce::uint32 armedAt = 0, assignedAt = 0;
        int lastAssigned = -1;
        std::set<int> noisyParams;       // parameters that move by themselves (meters, LFOs...)

        static constexpr int gestureFlag = 1 << 30;
        std::atomic<int> touched { -1 };   // parameter index (| gestureFlag), from any thread
        juce::AudioPluginInstance* listenedTo = nullptr;

        static inline PluginWindowContent* activeLearner = nullptr;   // one window learns at a time

        //==============================================================================
        void updateSize()
        {
            const juce::ScopedValueSetter<bool> svs (updatingSize, true);
            const int w = editor != nullptr ? editor->getWidth() : 0;
            const int h = editor != nullptr ? editor->getHeight() : 0;
            setSize (std::max (w, minimumWidth), h + barHeight);
        }

        juce::AudioProcessorParameter* getParam (int index) const
        {
            auto* instance = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
            return instance != nullptr ? instance->getParameters()[index] : nullptr;
        }

        juce::String paramName (int index) const
        {
            auto* param = getParam (index);
            return param != nullptr ? param->getName (64) : juce::String ("?");
        }

        //==============================================================================
        void startLearning()
        {
            auto* instance = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;

            if (instance == nullptr || tracker == nullptr)
                return stopLearning();

            if (activeLearner != nullptr && activeLearner != this)
                activeLearner->stopLearning();

            activeLearner = this;
            listenedTo = instance;
            instance->addListener (this);

            tracker->onLearnCC = [sp = juce::Component::SafePointer<PluginWindowContent> (this)] (int cc)
            {
                if (sp != nullptr)
                    sp->ccReceived (cc);
            };

            state = State::waitingForControl;
            pickedParam = -1;
            noisyParams.clear();
            armedAt = juce::Time::getMillisecondCounter();
            message.clear();
            learnButton.setToggleState (true, juce::dontSendNotification);
            updateStatus();
        }

        // Any thread (often the audio thread): just note it and look at it on the message thread
        void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override
        {
            touched.store (index);
            triggerAsyncUpdate();
        }

        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override
        {
            touched.store (index | gestureFlag);
            triggerAsyncUpdate();
        }

        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}

        void handleAsyncUpdate() override
        {
            const int t = touched.exchange (-1);

            if (t < 0 || state == State::off)
                return;

            const int index = t & ~gestureFlag;
            const bool gesture = (t & gestureFlag) != 0;
            const auto now = juce::Time::getMillisecondCounter();
            auto* instance = ext->getAudioPluginInstance();
            auto* param = getParam (index);

            if (instance == nullptr || param == nullptr || ! TrackerEngine::isMappableParameter (*instance, *param))
                return;

            // A value change without a gesture right after arming means the plugin moves it by itself
            if (! gesture)
            {
                if (noisyParams.count (index) > 0)
                    return;

                if (now - armedAt < 400)
                {
                    noisyParams.insert (index);
                    return;
                }
            }

            // The control just mapped may still be settling
            if (index == lastAssigned && now - assignedAt < 600)
                return;

            if (state == State::waitingForCC && index == pickedParam)
                return;

            pickedParam = index;
            state = State::waitingForCC;
            message.clear();

            juce::String current;

            for (auto& m : tracker->getCcMappings (plugin))
                if (m.paramIndex == index)
                    current = hex2 (m.cc);

            ccBox.setText (current, false);
            updateStatus();
            ccBox.grabKeyboardFocus();
            ccBox.selectAll();
        }

        void ccReceived (int cc)
        {
            if (state == State::waitingForCC)
            {
                assign (cc);
            }
            else if (state == State::waitingForControl)
            {
                message = describeCC (cc) + " received - touch a plugin control first";
                messageIsError = false;
                updateStatus();
            }
        }

        void assign (int cc)
        {
            if (ext == nullptr || tracker == nullptr || pickedParam < 0)
                return;

            if (const auto error = tracker->addCcMapping (*ext, pickedParam, cc); error.isNotEmpty())
            {
                message = error;
                messageIsError = true;
                updateStatus();
                return;
            }

            message = describeCC (cc) + "  ->  " + paramName (pickedParam);
            messageIsError = false;
            lastAssigned = pickedParam;
            assignedAt = juce::Time::getMillisecondCounter();
            pickedParam = -1;
            state = State::waitingForControl;
            updateStatus();
        }

        void updateStatus()
        {
            juce::String text;

            switch (state)
            {
                case State::off:
                    text = "Map plugin controls to MIDI CCs";
                    break;

                case State::waitingForControl:
                    text = (message.isNotEmpty() ? message + "  |  next: " : juce::String()) + "touch a control in the plugin";
                    break;

                case State::waitingForCC:
                    text = messageIsError && message.isNotEmpty() ? message + " - try another"
                                                                   : paramName (pickedParam) + "  ->  move a MIDI knob, or type CC (hex):";
                    break;
            }

            status.setText (text.toUpperCase(), juce::dontSendNotification);
            status.setColour (juce::Label::textColourId, messageIsError && message.isNotEmpty() && state != State::off
                                                             ? juce::Colour (0xff990000) : Palette::panelText);
            ccBox.setVisible (state == State::waitingForCC);
            resized();
            repaint();
        }

        //==============================================================================
        void updateMapButton()
        {
            const auto n = tracker != nullptr ? tracker->getCcMappings (plugin).size() : 0;
            mapButton.setButtonText (n > 0 ? "CC MAP (" + juce::String (static_cast<int> (n)) + ")" : juce::String ("CC MAP"));
        }

        void changeListenerCallback (juce::ChangeBroadcaster*) override     { updateMapButton(); }

        void showMappingsMenu()
        {
            if (tracker == nullptr || ext == nullptr)
                return;

            auto sp = juce::Component::SafePointer<PluginWindowContent> (this);
            const auto mappings = tracker->getCcMappings (plugin);

            juce::PopupMenu m;
            m.addSectionHeader ("CC MAPPINGS: " + plugin.getName().toUpperCase());

            if (mappings.empty())
                m.addItem ("(none: LEARN, touch a control, move a MIDI knob)", false, false, nullptr);

            for (const auto& map : mappings)
            {
                juce::PopupMenu sub;
                sub.addItem ("Remove", [sp, index = map.paramIndex]
                {
                    if (sp != nullptr)
                        sp->tracker->removeCcMapping (*sp->ext, index);
                });

                m.addSubMenu (describeCC (map.cc) + "  ->  " + map.paramName, sub);
            }

            if (! mappings.empty())
            {
                m.addSeparator();
                m.addItem ("Clear all", [sp]
                {
                    if (sp != nullptr)
                        sp->tracker->clearCcMappings (sp->plugin);
                });
            }

            m.addSeparator();
            m.addItem ("Pattern: C xx vv on this track sets the parameter mapped to CC xx", false, false, nullptr);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&mapButton));
        }

        JUCE_DECLARE_NON_COPYABLE (PluginWindowContent)
    };

    //==============================================================================
    /** A floating window holding a hosted plugin's own editor (opened via Plugin::showWindowExplicitly()). */
    class PluginWindow  : public juce::DocumentWindow
    {
    public:
        PluginWindow (te::Plugin& p, TrackerEngine* t)
            : DocumentWindow (p.getName(), juce::Colours::black, DocumentWindow::closeButton, true),
              plugin (p), tracker (t), content (p, t)
        {
            getConstrainer()->setMinimumOnscreenAmounts (0x10000, 50, 30, 50);
            setResizeLimits (100, 50, 4000, 4000);
            setUsingNativeTitleBar (true);
            setContentNonOwned (&content, true);
            recreateEditor();
            setBoundsConstrained (getLocalBounds() + plugin.windowState->choosePositionForPluginWindow());
            updateStoredBounds = true;
        }

        ~PluginWindow() override
        {
            updateStoredBounds = false;
            plugin.edit.flushPluginStateIfNeeded (plugin);
            setEditor (nullptr);
            clearContentComponent();   // before `content` goes
        }

        static std::unique_ptr<juce::Component> create (te::Plugin& plugin, TrackerEngine* tracker)
        {
            if (auto ext = dynamic_cast<te::ExternalPlugin*> (&plugin))
                if (ext->getAudioPluginInstance() == nullptr)
                    return {};

            auto w = std::make_unique<PluginWindow> (plugin, tracker);

            if (w->content.getEditor() == nullptr)
                return {};

            w->setVisible (true);
            w->toFront (false);
            return w;
        }

        void recreateEditor()
        {
            setEditor (nullptr);
            setEditor (plugin.createEditor());
        }

        void recreateEditorAsync()
        {
            content.stopLearning();   // the plugin may be getting a new instance
            setEditor (nullptr);

            juce::Timer::callAfterDelay (50, [sp = juce::Component::SafePointer<PluginWindow> (this)]
                                         {
                                             if (sp != nullptr)
                                                 sp->recreateEditor();
                                         });
        }

    private:
        te::Plugin& plugin;
        TrackerEngine* tracker;
        PluginWindowContent content;
        OffsetConstrainer offsetConstrainer;
        bool updateStoredBounds = false;

        void setEditor (std::unique_ptr<te::Plugin::EditorComponent> newEditor)
        {
            JUCE_AUTORELEASEPOOL
            {
                setConstrainer (nullptr);
                content.setEditor (nullptr);
                offsetConstrainer.inner = nullptr;

                if (newEditor == nullptr)
                    return;

                // setResizable() may recreate the native window, so it has to come before the editor goes
                // in: Apple's Audio Unit views take being removed from a window as "being deleted", and
                // moving one to a new window crashes, at the latest when that is closed.
                const bool canResize = newEditor->allowWindowResizing();
                setResizable (canResize, false);
                content.setEditor (std::move (newEditor));

                if (canResize)
                {
                    offsetConstrainer.inner = content.getEditor()->getBoundsConstrainer();
                    offsetConstrainer.setMinimumSize (minimumWidth, barHeight + 50);
                    setConstrainer (&offsetConstrainer);
                }
            }
        }

        void moved() override
        {
            if (updateStoredBounds)
            {
                plugin.windowState->lastWindowBounds = getBounds();
                plugin.edit.pluginChanged (plugin);
            }
        }

        // Opening the window gives it the keyboard: keys neither the plugin nor the learn strip wants
        // go to the tracker, so the note keys keep playing. (A plugin view that takes the keyboard
        // itself, e.g. a clicked web GUI, gets its keys directly from the OS.)
        bool keyPressed (const juce::KeyPress& key) override
        {
            if (dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr
                 && tracker != nullptr && tracker->onPluginWindowKey != nullptr
                 && tracker->onPluginWindowKey (tracker->getChannelOf (plugin), key))
                return true;

            return DocumentWindow::keyPressed (key);
        }

        bool keyStateChanged (bool isKeyDown) override
        {
            releaseNoteKey (false);
            return DocumentWindow::keyStateChanged (isKeyDown);
        }

        void focusOfChildComponentChanged (FocusChangeType) override
        {
            if (! hasKeyboardFocus (true))
                releaseNoteKey (true);
        }

        void releaseNoteKey (bool force)
        {
            if (tracker != nullptr && tracker->onPluginWindowKeyRelease != nullptr)
                tracker->onPluginWindowKeyRelease (force);
        }

        void closeButtonPressed() override              { plugin.windowState->closeWindowExplicitly(); }
        float getDesktopScaleFactor() const override    { return 1.0f; }

        JUCE_DECLARE_NON_COPYABLE (PluginWindow)
    };
}

//==============================================================================
std::unique_ptr<juce::Component> PluginUIBehaviour::createPluginWindow (te::PluginWindowState& pws)
{
    if (auto ws = dynamic_cast<te::Plugin::WindowState*> (&pws))
        return PluginWindow::create (ws->plugin, tracker);

    return {};
}

void PluginUIBehaviour::recreatePluginWindowContentAsync (te::Plugin& p)
{
    if (auto* w = dynamic_cast<PluginWindow*> (p.windowState->pluginWindow.get()))
        return w->recreateEditorAsync();

    UIBehaviour::recreatePluginWindowContentAsync (p);
}

} // namespace lt
