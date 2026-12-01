namespace ui = darwin::ui;

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor) : AudioProcessorEditor(processor), processor_(processor)
    {
        setLookAndFeel(&look_);
        for (int i = 0; i < processor_.getNumPrograms(); ++i)
            factory_.addItem(processor_.getProgramName(i), i + 1);
        factory_.setTextWhenNothingSelected("Factory presets");
        factory_.onChange = [this] {
            if (factory_.getSelectedId() > 0) {
                processor_.useFactory(factory_.getSelectedId() - 1);
                report("Factory patch loaded for MIDI.");
            }
        };

        seed_.setInputRestrictions(16, "0123456789abcdefABCDEF");
        seed_.setText("da471a21");
        seed_.setSelectAllWhenFocused(true);
        seed_.setName("Hexadecimal seed");
        configureSlider(strength_, .44, "Mutation strength");
        configureSlider(rate_, .32, "Mutation rate");

        for (std::size_t i = 0; i < darwin::geneCount; ++i)
            genes_.addItem(darwin::geneSpecs()[i].name, static_cast<int>(i) + 1);
        genes_.setSelectedId(1, juce::dontSendNotification);
        genes_.onChange = [this] { lock_.setToggleState(locked(), juce::dontSendNotification); };
        lock_.onClick = [this] { locks_.genes.set(static_cast<std::size_t>(genes_.getSelectedId() - 1), lock_.getToggleState()); };

        history_.onChange = [this] {
            const std::lock_guard lock(lab().control);
            const int generation = history_.getSelectedId() - 1;
            if (!lab().busy() && lab().session.visit(generation)) attachGeneration();
        };
        favourites_.setTextWhenNothingSelected("Saved sounds");
        favourites_.onChange = [this] { updateLibraryButtons(); };
        for (auto* component : std::array<juce::Component*, 22> {
                 &factory_, &seed_, &strength_, &rate_, &genes_, &lock_, &history_, &favourites_,
                 &initialise_, &evolve_, &stop_, &loadFavourite_, &hearFavourite_, &removeFavourite_,
                 &import_, &export_, &status_, &seedLabel_, &mutationLabel_, &libraryLabel_, &playLive_, &treeView_})
            addAndMakeVisible(*component);

        initialise_.onClick = [this] { generate(true); };
        evolve_.onClick = [this] { generate(false); };
        stop_.onClick = [this] { lab().stop(); };
        playLive_.onClick = [this] { lab().audition(processor_.liveGenome()); };
        evolve_.setColour(juce::TextButton::buttonColourId, ui::amber);
        evolve_.setColour(juce::TextButton::textColourOffId, ui::background);
        treeView_.setViewedComponent(&tree_, false);
        treeView_.setScrollBarThickness(7);
        tree_.onVisit = [this](int index) {
            const std::lock_guard lock(lab().control);
            if (!lab().busy() && lab().session.visit(index)) attachGeneration();
        };
        for (std::size_t i = 0; i < liveGenes_.size(); ++i) {
            const auto gene = liveGenes_[i];
            const auto& spec = darwin::geneSpecs()[static_cast<std::size_t>(gene)];
            auto& knob = knobs_[i];
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 20);
            knob.setTitle(spec.name);
            knob.setTooltip(spec.name);
            knob.setNumDecimalPlacesToDisplay(spec.maximum > 1000 ? 1 : 3);
            knob.setDoubleClickReturnValue(true, darwin::Genome::fromPatch({}).get(gene));
            knobNames_[i].setText(spec.name, juce::dontSendNotification);
            knobNames_[i].setJustificationType(juce::Justification::centred);
            knobNames_[i].setFont(ui::font(11, true));
            addAndMakeVisible(knob);
            addAndMakeVisible(knobNames_[i]);
            attachments_[i] = std::make_unique<juce::SliderParameterAttachment>(processor_.geneParameter(gene), knob);
        }
        loadFavourite_.onClick = [this] {
            if (const auto entry = favourite()) {
                processor_.useGenome(entry->genome);
                report("Saved sound loaded for MIDI.");
            }
        };
        hearFavourite_.onClick = [this] { if (const auto entry = favourite()) lab().audition(entry->genome); };
        removeFavourite_.onClick = [this] {
            const std::lock_guard lock(lab().control);
            if (lab().session.removeFavourite(favourites_.getSelectedId() - 1)) updateFavourites();
        };
        import_.onClick = [this] { exchangeDna(false); };
        export_.onClick = [this] { exchangeDna(true); };

        for (int i = 0; i < darwin::Population::size; ++i) {
            auto& card = cards_[i];
            card.name.setFont(ui::font(15, true));
            for (auto* component : std::array<juce::Component*, 5> {&card.name, &card.play, &card.parent, &card.use, &card.save})
                addAndMakeVisible(*component);
            card.play.onClick = [this, i] { if (const auto entry = candidate(i)) lab().audition(entry->genome); };
            card.parent.onClick = [this] { syncButtons(); repaint(); };
            card.use.onClick = [this, i] {
                if (const auto entry = candidate(i)) {
                    processor_.useGenome(entry->genome);
                    report("Candidate " + juce::String(i + 1) + " is live on MIDI.");
                }
            };
            card.save.onClick = [this, i] { save(i); };
        }
        setResizable(true, true);
        setResizeLimits(1000, 670, 1500, 980);
        setSize(1170, 750);
        const std::lock_guard lock(lab().control);
        attachGeneration();
        updateFavourites();
        restoreControls();
        if (lab().session.current() == nullptr && !lab().busy()) generate(true);
        startTimerHz(20);
    }

    ~Editor() override { lab().stop(); setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        const auto outer = getLocalBounds().toFloat();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff162522), outer.getTopLeft(),
                                               ui::background, outer.getBottomRight(), false));
        g.fillAll();
        g.setColour(ui::teal);
        juce::Path emblem;
        emblem.startNewSubPath(26, 54);
        emblem.cubicTo(27, 39, 52, 44, 52, 24);
        emblem.startNewSubPath(26, 24);
        emblem.cubicTo(27, 39, 52, 34, 52, 54);
        g.strokePath(emblem, juce::PathStrokeType(2, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (const int y : {29, 39, 49}) g.drawHorizontalLine(y, 31, 47);
        g.setColour(ui::text);
        g.setFont(ui::font(29, true));
        g.drawText("Darwin Synth", 65, 15, 250, 46, juce::Justification::centredLeft);
        ui::surface(g, ancestry_.toFloat(), ui::panel);
        ui::surface(g, library_.toFloat(), ui::panel);
        ui::surface(g, live_.toFloat(), ui::panel);

        g.setFont(ui::font(13, true));
        g.setColour(ui::muted);
        g.drawText("LINEAGE", ancestry_.withHeight(35).reduced(14, 0), juce::Justification::centredLeft);
        g.drawText("LIVE INSTRUMENT", live_.withHeight(29).reduced(14, 0), juce::Justification::centredLeft);
        for (int i = 0; i < static_cast<int>(cards_.size()); ++i) {
            const auto& card = cards_[i];
            const bool selected = card.parent.getToggleState();
            ui::surface(g, card.bounds.toFloat(), selected ? ui::raised.brighter(.16f) : ui::panel,
                        selected ? ui::teal : ui::border);
            const auto graph = card.graph.toFloat();
            g.setColour(ui::background.withAlpha(.9f));
            g.fillRoundedRectangle(graph, 5);
            g.setColour(ui::border);
            g.drawLine(graph.getX() + 6, graph.getCentreY(), graph.getRight() - 6, graph.getCentreY());
            if (!wavesVisible_) continue;
            g.setColour(selected ? ui::teal : ui::teal.withAlpha(.72f));
            const auto& waveform = waves_[i];
            for (std::size_t j = 0; j < waveform.size(); ++j) {
                const auto x = graph.getX() + 6 + (graph.getWidth() - 12) * float(j) / float(waveform.size() - 1);
                const auto half = graph.getHeight() * .42f;
                g.drawLine(x, graph.getCentreY() - half * waveform[j][1],
                           x, graph.getCentreY() - half * waveform[j][0], 1.0f);
            }
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(22, 16);
        auto top = area.removeFromTop(49);
        top.removeFromLeft(268);
        stop_.setBounds(top.removeFromRight(106).reduced(3, 7));
        playLive_.setBounds(top.removeFromRight(105).reduced(3, 7));
        factory_.setBounds(top.removeFromRight(168).reduced(3, 7));
        history_.setBounds(top.removeFromRight(165).reduced(3, 7));
        area.removeFromTop(4);

        status_.setBounds(area.removeFromBottom(28).reduced(1, 0));
        auto side = area.removeFromRight(257);
        area.removeFromRight(14);
        library_ = side.removeFromBottom(165);
        side.removeFromBottom(12);
        ancestry_ = side;
        treeView_.setBounds(ancestry_.withTrimmedTop(34).reduced(10, 5));
        auto libraryContents = library_.reduced(13, 10);
        libraryLabel_.setBounds(libraryContents.removeFromTop(29));
        favourites_.setBounds(libraryContents.removeFromTop(33));
        auto actions = libraryContents.removeFromTop(39).reduced(0, 5);
        hearFavourite_.setBounds(actions.removeFromLeft(actions.getWidth() / 3).reduced(1, 0));
        loadFavourite_.setBounds(actions.removeFromLeft(actions.getWidth() / 2).reduced(1, 0));
        removeFavourite_.setBounds(actions.reduced(1, 0));
        actions = libraryContents.removeFromTop(33);
        import_.setBounds(actions.removeFromLeft(actions.getWidth() / 2).reduced(1, 0));
        export_.setBounds(actions.reduced(1, 0));

        auto evolution = area.removeFromTop(41);
        seedLabel_.setBounds(evolution.removeFromLeft(40));
        seed_.setBounds(evolution.removeFromLeft(134).reduced(3, 4));
        initialise_.setBounds(evolution.removeFromLeft(132).reduced(3, 4));
        evolve_.setBounds(evolution.removeFromRight(114).reduced(3, 4));
        genes_.setBounds(evolution.removeFromLeft(std::min(176, evolution.getWidth() - 80)).reduced(3, 4));
        lock_.setBounds(evolution.removeFromLeft(80).reduced(3, 4));

        auto tuning = area.removeFromTop(40);
        mutationLabel_.setBounds(tuning.removeFromLeft(136));
        strength_.setBounds(tuning.removeFromLeft(tuning.getWidth() / 2).reduced(5, 1));
        rate_.setBounds(tuning.reduced(5, 1));
        area.removeFromTop(4);

        live_ = area.removeFromBottom(133);
        area.removeFromBottom(13);
        auto knobs = live_.withTrimmedTop(28).reduced(10, 4);
        for (std::size_t i = 0; i < liveGenes_.size(); ++i) {
            auto cell = knobs.removeFromLeft(knobs.getWidth() / static_cast<int>(liveGenes_.size() - i));
            knobNames_[i].setBounds(cell.removeFromTop(16));
            knobs_[i].setBounds(cell.reduced(1, 0));
        }

        const int height = area.getHeight() / 2;
        for (int row = 0; row < 2; ++row) {
            auto rowArea = area.removeFromTop(height);
            const int width = rowArea.getWidth() / 4;
            for (int col = 0; col < 4; ++col) {
                auto& card = cards_[row * 4 + col];
                card.bounds = rowArea.removeFromLeft(width).reduced(3, 3);
                auto bounds = card.bounds.reduced(9, 7);
                card.name.setBounds(bounds.removeFromTop(27));
                auto second = bounds.removeFromBottom(25);
                auto first = bounds.removeFromBottom(25);
                card.graph = bounds.reduced(0, 4);
                card.play.setBounds(first.removeFromLeft(first.getWidth() / 2).reduced(1, 0));
                card.parent.setBounds(first.reduced(1, 0));
                card.use.setBounds(second.removeFromLeft(second.getWidth() / 2).reduced(1, 0));
                card.save.setBounds(second.reduced(1, 0));
            }
        }
        const std::lock_guard lock(lab().control);
        tree_.rebuild(lab().session, treeView_.getWidth() - 6);
    }

private:
    struct Card {
        juce::Rectangle<int> bounds, graph;
        juce::Label name;
        juce::TextButton play {"Play"}, use {"Use"}, save {"Save"};
        juce::ToggleButton parent {"Parent"};
    };

    darwin::Lab& lab() const { return processor_.lab; }

    static void configureSlider(juce::Slider& slider, double value, const juce::String& label)
    {
        slider.setRange(0, 1, .01);
        slider.setValue(value);
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
        slider.setTitle(label);
        slider.setTooltip(label);
    }

    bool locked() const { return locks_.genes[static_cast<std::size_t>(genes_.getSelectedId() - 1)]; }

    std::optional<darwin::Candidate> candidate(int i) const
    {
        const std::lock_guard lock(lab().control);
        const auto* node = lab().session.current();
        return node == nullptr ? std::nullopt : std::optional<darwin::Candidate>(node->population.candidates[i]);
    }

    std::optional<darwin::Favourite> favourite() const
    {
        const std::lock_guard lock(lab().control);
        const auto selected = static_cast<std::size_t>(favourites_.getSelectedId() - 1);
        const auto& entries = lab().session.favourites();
        return selected < entries.size() ? std::optional<darwin::Favourite>(entries[selected]) : std::nullopt;
    }

    void report(const juce::String& message) { status_.setText(message, juce::dontSendNotification); }

    std::uint8_t selectedParents() const
    {
        std::uint8_t parents = 0;
        for (int i = 0; i < darwin::Population::size; ++i)
            if (cards_[i].parent.getToggleState()) parents |= static_cast<std::uint8_t>(1U << i);
        return parents;
    }

    void generate(bool root)
    {
        const auto seedText = seed_.getText().toStdString();
        std::uint64_t seed = 0;
        const auto result = std::from_chars(seedText.data(), seedText.data() + seedText.size(), seed, 16);
        if (result.ec != std::errc{} || result.ptr != seedText.data() + seedText.size()) {
            report("Enter up to 16 hexadecimal digits for the seed.");
            return;
        }
        const darwin::EvolutionSettings settings {static_cast<float>(rate_.getValue()),
                                                   static_cast<float>(strength_.getValue()), locks_};
        if (!lab().start(root, seed, selectedParents(), settings)) {
            report("Select parents, or start a new population. The session holds up to 128 generations.");
            return;
        }
        report(root ? "Rendering the initial population..." : "Rendering and comparing offspring...");
        syncButtons();
    }

    void attachGeneration()
    {
        const std::lock_guard lock(lab().control);
        const auto& session = lab().session;
        history_.clear(juce::dontSendNotification);
        for (int i = 0; i < static_cast<int>(session.history().size()); ++i) {
            const auto& entry = session.history()[i];
            const auto origin = entry.parent < 0 ? " / Root" : " from G" + juce::String(entry.parent + 1);
            history_.addItem("G" + juce::String(i + 1) + origin, i + 1);
        }
        history_.setSelectedId(session.cursor() + 1, juce::dontSendNotification);
        tree_.rebuild(session, treeView_.getWidth() - 6);
        const auto scroll = std::max(0, tree_.currentRow() - treeView_.getHeight() / 2);
        treeView_.setViewPosition(treeView_.getViewPositionX(), scroll);
        ++wantWaves_;
        wavesVisible_ = false;
        for (int i = 0; i < darwin::Population::size; ++i) {
            auto& card = cards_[i];
            card.parent.setToggleState(false, juce::dontSendNotification);
            const auto entry = candidate(i);
            juce::String name = "Voice " + juce::String(i + 1);
            if (entry) {
                if (entry->elite) name += " · Elite";
                if (entry->parents != 0) {
                    name += "  /";
                    for (int p = 0; p < darwin::Population::size; ++p)
                        if ((entry->parents & (1U << p)) != 0) name += " " + juce::String(p + 1);
                }
            }
            card.name.setText(name, juce::dontSendNotification);
        }
        syncButtons();
        repaint();
    }

    void syncButtons()
    {
        const std::lock_guard lock(lab().control);
        initialise_.setEnabled(!lab().busy());
        evolve_.setEnabled(!lab().busy() && selectedParents() != 0);
        history_.setEnabled(!lab().busy() && lab().session.current() != nullptr);
        tree_.navigating = history_.isEnabled();
        for (auto& card : cards_)
            for (auto* control : std::array<juce::Button*, 4> {&card.play, &card.parent, &card.use, &card.save})
                control->setEnabled(lab().session.current() != nullptr);
    }

    void save(int i)
    {
        const std::lock_guard lock(lab().control);
        const auto entry = candidate(i);
        const int generation = lab().session.cursor();
        if (!entry) return;
        const auto label = ("G" + juce::String(generation + 1) + " / Candidate " + juce::String(i + 1)).toStdString();
        report(lab().session.saveFavourite({label, entry->genome, generation, i})
            ? "Candidate saved to your library." : "Already saved or library is full.");
        updateFavourites();
    }

    void updateFavourites()
    {
        const std::lock_guard lock(lab().control);
        favourites_.clear(juce::dontSendNotification);
        int item = 0;
        for (const auto& entry : lab().session.favourites()) favourites_.addItem(entry.label, ++item);
        if (item > 0) favourites_.setSelectedId(item, juce::dontSendNotification);
        updateLibraryButtons();
    }

    void updateLibraryButtons()
    {
        const bool selected = favourites_.getSelectedId() > 0;
        hearFavourite_.setEnabled(selected);
        loadFavourite_.setEnabled(selected);
        removeFavourite_.setEnabled(selected);
    }

    void exchangeDna(bool writing)
    {
        if (chooser_ != nullptr) return;
        const auto initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                 .getChildFile("Darwin DNA.json");
        chooser_ = std::make_unique<juce::FileChooser>(writing ? "Save Darwin DNA" : "Load Darwin DNA",
                                                      initial, "*.json");
        const auto flags = juce::FileBrowserComponent::canSelectFiles
            | (writing ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                       : juce::FileBrowserComponent::openMode);
        const juce::Component::SafePointer<Editor> self(this);
        chooser_->launchAsync(flags, [self, writing](const juce::FileChooser& chooser) {
            if (self == nullptr) return;
            const auto file = chooser.getResult();
            if (file != juce::File{}) {
                if (writing) {
                    const auto ok = file.withFileExtension("json").replaceWithText(
                        darwin::genomeJson(self->processor_.liveGenome()));
                    self->report(ok ? "Active DNA exported." : "Unable to write the DNA file.");
                } else {
                    const auto genome = file.getSize() <= 32768 ? darwin::readGenomeJson(file.loadFileAsString()) : std::nullopt;
                    if (genome) {
                        self->processor_.useGenome(*genome);
                        const std::lock_guard lock(self->lab().control);
                        self->lab().session.saveFavourite({file.getFileNameWithoutExtension().substring(0, 24).toStdString(),
                                                          *genome});
                        self->updateFavourites();
                    }
                    self->report(genome ? "DNA loaded for MIDI." : "The file is not valid Darwin DNA.");
                }
            }
            juce::MessageManager::callAsync([self] { if (self != nullptr) self->chooser_.reset(); });
        });
    }

    void timerCallback() override
    {
        const std::lock_guard lock(lab().control);
        if (displayedRevision_ != lab().revision) {
            displayedRevision_ = lab().revision;
            attachGeneration();
            updateFavourites();
            restoreControls();
            report("Project state restored.");
        }
        updateWaveforms();
        const bool wasBusy = lab().busy();
        switch (lab().poll()) {
            case darwin::Lab::Poll::added:
                attachGeneration();
                report("Generation " + juce::String(lab().session.cursor() + 1) + " ready. Play candidates and select parents.");
                seed_.setText(juce::String::toHexString(static_cast<juce::int64>(lab().session.current()->seed + 1)),
                              juce::dontSendNotification);
                break;
            case darwin::Lab::Poll::rejected:
                syncButtons();
                report("No viable offspring. Try different parents or unlock a gene.");
                break;
            case darwin::Lab::Poll::waiting:
                if (wasBusy && !lab().busy()) syncButtons();
                break;
        }
    }

    void restoreControls()
    {
        if (const auto* generation = lab().session.current()) {
            strength_.setValue(generation->settings.strength, juce::dontSendNotification);
            rate_.setValue(generation->settings.rate, juce::dontSendNotification);
            locks_ = generation->settings.locks;
            lock_.setToggleState(locked(), juce::dontSendNotification);
            seed_.setText(juce::String::toHexString(static_cast<juce::int64>(generation->seed + 1)),
                          juce::dontSendNotification);
        }
    }

    void updateWaveforms()
    {
        if (wavework_.valid()) {
            if (wavework_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            try {
                auto result = wavework_.get();
                if (queuedWaves_ == wantWaves_) {
                    waves_ = std::move(result);
                    wavesVisible_ = true;
                    repaint();
                }
            } catch (const std::exception&) {
                report("Unable to render waveforms.");
            }
        }
        if (queuedWaves_ == wantWaves_) return;
        const auto* generation = lab().session.current();
        if (generation == nullptr) return;
        std::array<darwin::Genome, darwin::Population::size> genomes;
        for (int i = 0; i < darwin::Population::size; ++i) genomes[i] = generation->population.candidates[i].genome;
        queuedWaves_ = wantWaves_;
        wavework_ = std::async(std::launch::async, [genomes] {
            WaveBank result;
            for (int i = 0; i < darwin::Population::size; ++i)
                result[i] = darwin::summariseWaveform(darwin::renderAudition(genomes[i], 24000));
            return result;
        });
    }

    using WaveBank = std::array<darwin::Waveform, darwin::Population::size>;
    Processor& processor_;
    ui::LabStyle look_;
    unsigned displayedRevision_ = 0;
    std::array<Card, darwin::Population::size> cards_;
    juce::ComboBox factory_, history_, favourites_, genes_;
    juce::TextEditor seed_;
    juce::Slider strength_, rate_;
    darwin::Locks locks_;
    juce::ToggleButton lock_ {"Lock gene"};
    juce::TextButton initialise_ {"New population"}, evolve_ {"Evolve"}, stop_ {"Stop preview"}, playLive_ {"Play live"};
    juce::TextButton loadFavourite_ {"Use"}, hearFavourite_ {"Play"}, removeFavourite_ {"Remove"};
    juce::TextButton import_ {"Import DNA"}, export_ {"Export DNA"};
    juce::Label status_, seedLabel_ {"", "Seed"}, mutationLabel_ {"", "Strength / Rate"};
    juce::Label libraryLabel_ {"", "SAVED SOUNDS"};
    ui::LineageCanvas tree_;
    juce::Viewport treeView_;
    juce::Rectangle<int> ancestry_, library_, live_;
    static constexpr std::array liveGenes_ {darwin::Gene::cutoff, darwin::Gene::resonance, darwin::Gene::filterDepth,
        darwin::Gene::attack, darwin::Gene::release, darwin::Gene::fm, darwin::Gene::chorus, darwin::Gene::gain};
    std::array<juce::Slider, liveGenes_.size()> knobs_;
    std::array<juce::Label, liveGenes_.size()> knobNames_;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, liveGenes_.size()> attachments_;
    WaveBank waves_ {};
    unsigned wantWaves_ = 0, queuedWaves_ = 0;
    bool wavesVisible_ = false;
    std::future<WaveBank> wavework_;
    std::unique_ptr<juce::FileChooser> chooser_;
};
