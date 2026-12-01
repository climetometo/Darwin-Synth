class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor) : AudioProcessorEditor(processor), processor_(processor)
    {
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
        for (auto* component : std::array<juce::Component*, 21> {
                 &factory_, &seed_, &strength_, &rate_, &genes_, &lock_, &history_, &favourites_,
                 &initialise_, &evolve_, &stop_, &loadFavourite_, &hearFavourite_, &removeFavourite_,
                 &import_, &export_, &status_, &seedLabel_, &mutationLabel_, &locksLabel_, &libraryLabel_})
            addAndMakeVisible(*component);

        initialise_.onClick = [this] { generate(true); };
        evolve_.onClick = [this] { generate(false); };
        stop_.onClick = [this] { lab().stop(); };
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
            card.name.setColour(juce::Label::textColourId, juce::Colour(0xff9be6d3));
            for (auto* component : std::array<juce::Component*, 5> {&card.name, &card.play, &card.parent, &card.use, &card.save})
                addAndMakeVisible(*component);
            card.play.onClick = [this, i] { if (const auto entry = candidate(i)) lab().audition(entry->genome); };
            card.parent.onClick = [this] { syncButtons(); };
            card.use.onClick = [this, i] {
                if (const auto entry = candidate(i)) {
                    processor_.useGenome(entry->genome);
                    report("Candidate " + juce::String(i + 1) + " is live on MIDI.");
                }
            };
            card.save.onClick = [this, i] { save(i); };
        }
        setSize(920, 570);
        const std::lock_guard lock(lab().control);
        attachGeneration();
        updateFavourites();
        if (lab().session.current() == nullptr && !lab().busy()) generate(true);
        startTimerHz(20);
    }

    ~Editor() override { lab().stop(); }

    void paint(juce::Graphics& graphics) override
    {
        graphics.fillAll(juce::Colour(0xff111a20));
        graphics.setColour(juce::Colour(0xff9be6d3));
        graphics.setFont(juce::FontOptions(28.0f, juce::Font::bold));
        graphics.drawText("Darwin Synth", 23, 14, 250, 42, juce::Justification::centredLeft);
        graphics.setColour(juce::Colour(0xff1c2a33));
        for (const auto& card : cards_) graphics.fillRoundedRectangle(card.bounds.toFloat(), 8.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(22);
        auto top = area.removeFromTop(43);
        top.removeFromLeft(254);
        factory_.setBounds(top.removeFromLeft(165).withHeight(30));
        top.removeFromLeft(12);
        history_.setBounds(top.removeFromLeft(200).withHeight(30));
        top.removeFromLeft(12);
        stop_.setBounds(top.removeFromLeft(120).withHeight(30));

        auto settings = area.removeFromTop(85);
        auto first = settings.removeFromTop(38);
        seedLabel_.setBounds(first.removeFromLeft(52));
        seed_.setBounds(first.removeFromLeft(150).reduced(2, 3));
        initialise_.setBounds(first.removeFromLeft(116).reduced(3, 3));
        evolve_.setBounds(first.removeFromRight(152).reduced(3, 3));
        mutationLabel_.setBounds(first.removeFromLeft(99));
        strength_.setBounds(first.removeFromLeft(first.getWidth() / 2).reduced(2, 3));
        rate_.setBounds(first.reduced(2, 3));
        auto lockRow = settings.removeFromTop(36);
        locksLabel_.setBounds(lockRow.removeFromLeft(120));
        genes_.setBounds(lockRow.removeFromLeft(180).reduced(3, 3));
        lock_.setBounds(lockRow.removeFromLeft(115).reduced(3, 3));
        import_.setBounds(lockRow.removeFromRight(110).reduced(3, 3));
        export_.setBounds(lockRow.removeFromRight(110).reduced(3, 3));

        auto bottom = area.removeFromBottom(84);
        auto library = bottom.removeFromTop(38);
        libraryLabel_.setBounds(library.removeFromLeft(94));
        favourites_.setBounds(library.removeFromLeft(240).reduced(3, 3));
        hearFavourite_.setBounds(library.removeFromLeft(92).reduced(3, 3));
        loadFavourite_.setBounds(library.removeFromLeft(92).reduced(3, 3));
        removeFavourite_.setBounds(library.removeFromLeft(90).reduced(3, 3));
        status_.setBounds(bottom);

        const int height = area.getHeight() / 2;
        for (int row = 0; row < 2; ++row) {
            auto rowArea = area.removeFromTop(height);
            const int width = rowArea.getWidth() / 4;
            for (int col = 0; col < 4; ++col) {
                auto& card = cards_[row * 4 + col];
                card.bounds = rowArea.removeFromLeft(width).reduced(4);
                auto bounds = card.bounds.reduced(10);
                card.name.setBounds(bounds.removeFromTop(53));
                bounds.removeFromTop(9);
                auto actions = bounds.removeFromTop(34);
                card.play.setBounds(actions.removeFromLeft(actions.getWidth() / 2).reduced(1));
                card.parent.setBounds(actions.reduced(1));
                card.use.setBounds(bounds.removeFromLeft(bounds.getWidth() / 2).withHeight(34).reduced(1));
                card.save.setBounds(bounds.withHeight(34).reduced(1));
            }
        }
    }

private:
    struct Card {
        juce::Rectangle<int> bounds;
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
            const auto origin = entry.parent < 0 ? " · root" : " ← G" + juce::String(entry.parent + 1);
            history_.addItem("G" + juce::String(i + 1) + origin, i + 1);
        }
        history_.setSelectedId(session.cursor() + 1, juce::dontSendNotification);
        for (int i = 0; i < darwin::Population::size; ++i) {
            auto& card = cards_[i];
            card.parent.setToggleState(false, juce::dontSendNotification);
            const auto entry = candidate(i);
            juce::String name = "Candidate " + juce::String(i + 1);
            if (entry) {
                if (entry->elite) name += " · Elite";
                if (entry->parents != 0) {
                    name += "\nParents";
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
            report("Project state restored.");
        }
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

    Processor& processor_;
    unsigned displayedRevision_ = 0;
    std::array<Card, darwin::Population::size> cards_;
    juce::ComboBox factory_, history_, favourites_, genes_;
    juce::TextEditor seed_;
    juce::Slider strength_, rate_;
    darwin::Locks locks_;
    juce::ToggleButton lock_ {"Locked"};
    juce::TextButton initialise_ {"New population"}, evolve_ {"Evolve"}, stop_ {"Stop preview"};
    juce::TextButton loadFavourite_ {"Use"}, hearFavourite_ {"Play"}, removeFavourite_ {"Remove"};
    juce::TextButton import_ {"Import DNA"}, export_ {"Export live DNA"};
    juce::Label status_, seedLabel_ {"", "Seed"}, mutationLabel_ {"", "Strength / rate"};
    juce::Label locksLabel_ {"", "Parameter lock"}, libraryLabel_ {"", "Favourites"};
    std::unique_ptr<juce::FileChooser> chooser_;
};
