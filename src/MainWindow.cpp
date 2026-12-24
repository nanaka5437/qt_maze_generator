#include "MainWindow.h"
#include "generators/GeneratorCatalog.h"
#include "solvers/SolverCatalog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QResizeEvent>
#include <QSplitter>
#include <QGridLayout>
#include <QFile>
#include <QDebug>
#include <QFrame>
#include <QRandomGenerator>
#include <QScrollArea>
#include <algorithm>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupUI();
    loadStyleSheet();

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::onTimerTick);

    // Initial speed setting
    onSpeedChanged(m_speedSlider->value());

    updateUIStates();
}

MainWindow::~MainWindow()
{
}

void MainWindow::setupUI()
{
    setWindowTitle("Qt6 C++ Maze Generator & Solver");
    resize(1024, 768);

    m_model = new MazeModel(this);
    m_canvas = new MazeCanvas(this);
    m_canvas->setModel(m_model);

    connect(m_model, &MazeModel::statusUpdated, this, &MainWindow::updateStatus);

    // Main central splitter
    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
    setCentralWidget(splitter);

    // --- Left Sidebar Panel (Scrollable) ---
    QScrollArea *scrollArea = new QScrollArea(splitter);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setFrameShape(QFrame::NoFrame);

    QFrame *sidebar = new QFrame(scrollArea);
    sidebar->setObjectName("sidebar");
    QVBoxLayout *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(12, 12, 12, 12);
    sideLayout->setSpacing(8);
    scrollArea->setWidget(sidebar);

    // 1. Grid Size Settings
    QGroupBox *sizeGroup = new QGroupBox("Grid Settings", sidebar);
    QFormLayout *sizeForm = new QFormLayout(sizeGroup);
    sizeForm->setSpacing(6);

    m_widthSpin = new QSpinBox(sizeGroup);
    m_widthSpin->setRange(5, 199);
    m_widthSpin->setValue(31);
    m_widthSpin->setSingleStep(2); // Keep odd values
    // Report a typed size only once it is complete. Reacting to every keystroke
    // resized the grid halfway through, and rounding "10" up to 11 while the
    // user was typing 101 turned the result into 111.
    m_widthSpin->setKeyboardTracking(false);
    connect(m_widthSpin, qOverload<int>(&QSpinBox::valueChanged), this, &MainWindow::onSizeChanged);

    m_heightSpin = new QSpinBox(sizeGroup);
    m_heightSpin->setRange(5, 199);
    m_heightSpin->setValue(31);
    m_heightSpin->setSingleStep(2); // Keep odd values
    m_heightSpin->setKeyboardTracking(false);
    connect(m_heightSpin, qOverload<int>(&QSpinBox::valueChanged), this, &MainWindow::onSizeChanged);

    sizeForm->addRow("Grid Width:", m_widthSpin);
    sizeForm->addRow("Grid Height:", m_heightSpin);
    sideLayout->addWidget(sizeGroup);

    // 2. Generator Settings
    QGroupBox *genGroup = new QGroupBox("Maze Generator", sidebar);
    QVBoxLayout *genLayout = new QVBoxLayout(genGroup);
    genLayout->setSpacing(6);

    m_genAlgoCombo = new QComboBox(genGroup);
    for (const GeneratorInfo& info : generatorCatalog()) {
        m_genAlgoCombo->addItem(info.displayName, info.id);
    }
    genLayout->addWidget(m_genAlgoCombo);

    QHBoxLayout *genButtonsLayout = new QHBoxLayout();
    genButtonsLayout->setSpacing(6);

    m_generateBtn = new QPushButton("Generate", genGroup);
    m_generateBtn->setObjectName("generateBtn");
    connect(m_generateBtn, &QPushButton::clicked, this, &MainWindow::onGenerateClicked);
    genButtonsLayout->addWidget(m_generateBtn);

    m_instantGenBtn = new QPushButton("Instant", genGroup);
    connect(m_instantGenBtn, &QPushButton::clicked, this, &MainWindow::onInstantGenerateClicked);
    genButtonsLayout->addWidget(m_instantGenBtn);
    genLayout->addLayout(genButtonsLayout);

    // Seed controls. The seed is always shown, so an interesting maze can be
    // pinned and replayed, or the same seed compared across algorithms.
    QHBoxLayout *seedLayout = new QHBoxLayout();
    seedLayout->setSpacing(6);

    m_seedSpin = new QSpinBox(genGroup);
    m_seedSpin->setRange(1, 999999);
    m_seedSpin->setValue(static_cast<int>(m_model->seed() % 999999) + 1);
    m_seedSpin->setPrefix("Seed ");

    m_newSeedBtn = new QPushButton("New", genGroup);
    m_newSeedBtn->setToolTip("Pick a new random seed");
    connect(m_newSeedBtn, &QPushButton::clicked, this, [this]() {
        m_seedSpin->setValue(QRandomGenerator::global()->bounded(1, 1000000));
    });

    seedLayout->addWidget(m_seedSpin);
    seedLayout->addWidget(m_newSeedBtn);
    genLayout->addLayout(seedLayout);

    m_fixedSeedCheck = new QCheckBox("Reuse this seed", genGroup);
    m_fixedSeedCheck->setToolTip("Off: every run draws a new seed and shows it here");
    genLayout->addWidget(m_fixedSeedCheck);

    sideLayout->addWidget(genGroup);

    // 3. Solver Settings
    QGroupBox *solveGroup = new QGroupBox("Maze Solver", sidebar);
    QVBoxLayout *solveLayout = new QVBoxLayout(solveGroup);
    solveLayout->setSpacing(6);

    m_solveAlgoCombo = new QComboBox(solveGroup);
    for (const SolverInfo& info : solverCatalog()) {
        m_solveAlgoCombo->addItem(info.displayName, info.id);
    }
    solveLayout->addWidget(m_solveAlgoCombo);

    QHBoxLayout *solveButtonsLayout = new QHBoxLayout();
    solveButtonsLayout->setSpacing(6);

    m_solveBtn = new QPushButton("Solve", solveGroup);
    m_solveBtn->setObjectName("solveBtn");
    connect(m_solveBtn, &QPushButton::clicked, this, &MainWindow::onSolveClicked);
    solveButtonsLayout->addWidget(m_solveBtn);

    m_instantSolveBtn = new QPushButton("Instant", solveGroup);
    connect(m_instantSolveBtn, &QPushButton::clicked, this, &MainWindow::onInstantSolveClicked);
    solveButtonsLayout->addWidget(m_instantSolveBtn);
    solveLayout->addLayout(solveButtonsLayout);
    sideLayout->addWidget(solveGroup);

    // 4. Control Settings
    QGroupBox *controlGroup = new QGroupBox("Simulation Controls", sidebar);
    QVBoxLayout *ctrlLayout = new QVBoxLayout(controlGroup);
    ctrlLayout->setSpacing(6);

    // Speed Slider
    QHBoxLayout *speedLayout = new QHBoxLayout();
    QLabel *speedLabel = new QLabel("Delay:", controlGroup);
    m_speedSlider = new QSlider(Qt::Horizontal, controlGroup);
    m_speedSlider->setRange(1, 250);
    m_speedSlider->setValue(15);
    m_speedValLabel = new QLabel("15 ms", controlGroup);
    m_speedValLabel->setMinimumWidth(70);
    speedLayout->addWidget(speedLabel);
    speedLayout->addWidget(m_speedSlider);
    speedLayout->addWidget(m_speedValLabel);
    ctrlLayout->addLayout(speedLayout);
    connect(m_speedSlider, &QSlider::valueChanged, this, &MainWindow::onSpeedChanged);

    // Play/Pause and Step controls
    QHBoxLayout *playStepLayout = new QHBoxLayout();
    m_playPauseBtn = new QPushButton("Pause", controlGroup);
    m_playPauseBtn->setObjectName("playPauseBtn");
    connect(m_playPauseBtn, &QPushButton::clicked, this, &MainWindow::onPlayPauseClicked);

    m_stepBtn = new QPushButton("Step", controlGroup);
    connect(m_stepBtn, &QPushButton::clicked, this, &MainWindow::onStepClicked);

    playStepLayout->addWidget(m_playPauseBtn);
    playStepLayout->addWidget(m_stepBtn);
    ctrlLayout->addLayout(playStepLayout);

    QGridLayout *clearLayout = new QGridLayout();
    clearLayout->setSpacing(6);

    m_clearPathBtn = new QPushButton("Clear Path", controlGroup);
    connect(m_clearPathBtn, &QPushButton::clicked, this, &MainWindow::onClearPathClicked);
    clearLayout->addWidget(m_clearPathBtn, 0, 0);

    m_clearAllBtn = new QPushButton("Fill Walls", controlGroup);
    m_clearAllBtn->setObjectName("clearBtn");
    connect(m_clearAllBtn, &QPushButton::clicked, this, &MainWindow::onClearAllClicked);
    clearLayout->addWidget(m_clearAllBtn, 0, 1);

    m_resetEmptyBtn = new QPushButton("Empty Grid", controlGroup);
    connect(m_resetEmptyBtn, &QPushButton::clicked, this, &MainWindow::onResetEmptyClicked);
    clearLayout->addWidget(m_resetEmptyBtn, 1, 0, 1, 2);
    ctrlLayout->addLayout(clearLayout);

    sideLayout->addWidget(controlGroup);

    // 5. Status Panel
    m_statusLabel = new QLabel("Status: Idle", sidebar);
    m_statusLabel->setObjectName("statusLabel");
    m_statusLabel->setWordWrap(true);
    sideLayout->addWidget(m_statusLabel);

    sideLayout->addStretch();

    // Set minimum sizes to prevent layout collapse
    scrollArea->setMinimumWidth(280);
    m_canvas->setMinimumSize(400, 400);

    // Add widgets to splitter
    splitter->addWidget(scrollArea);
    splitter->addWidget(m_canvas);

    // Set initial splitter sizes
    splitter->setSizes({300, 724});

    // Set splitter ratios
    splitter->setStretchFactor(0, 0); // Sidebar takes min width
    splitter->setStretchFactor(1, 1); // Canvas expands

#ifdef Q_OS_WASM
    m_splitter = splitter;
    m_sidebarScroll = scrollArea;
    applyResponsiveLayout();
#endif
}

#ifdef Q_OS_WASM
// A browser window can be narrower than sidebar + canvas together, and unlike a
// desktop window it cannot be resized by the user to fix that. Below 760 px the
// splitter stacks instead: controls on top, maze underneath.
void MainWindow::applyResponsiveLayout()
{
    if (!m_splitter || !m_sidebarScroll || !m_canvas) {
        return;
    }

    const bool narrow = width() < 760;
    m_splitter->setOrientation(narrow ? Qt::Vertical : Qt::Horizontal);
    if (narrow) {
        m_sidebarScroll->setMinimumWidth(0);
        m_canvas->setMinimumSize(160, 160);
        m_splitter->setSizes({qRound(height() * 0.45), qRound(height() * 0.55)});
    } else {
        m_sidebarScroll->setMinimumWidth(280);
        m_canvas->setMinimumSize(400, 400);
        m_splitter->setSizes({300, qMax(320, width() - 300)});
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    applyResponsiveLayout();
}
#endif

void MainWindow::loadStyleSheet()
{
    // The stylesheet is compiled into the binary, so this cannot depend on the
    // working directory or on a file being copied next to the executable.
    QFile file(":/styles.qss");
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        qWarning() << "Failed to load embedded stylesheet:" << file.errorString();
        return;
    }
    setStyleSheet(QLatin1String(file.readAll()));
}

void MainWindow::onGenerateClicked()
{
    if (m_model->isGenerating()) {
        m_timer->stop();
        m_model->cancelGeneration();
        updateUIStates();
        return;
    }

    m_timer->stop();
    applySeed();
    m_model->initGeneration(m_genAlgoCombo->currentData().toString());
    m_timer->start();
    updateUIStates();
}

void MainWindow::onInstantGenerateClicked()
{
    m_timer->stop();
    applySeed();
    m_model->generateInstant(m_genAlgoCombo->currentData().toString());
    updateUIStates();
}

void MainWindow::onSolveClicked()
{
    if (m_model->isSolving()) {
        m_timer->stop();
        m_model->cancelSolving();
        updateUIStates();
        return;
    }

    m_timer->stop();
    m_model->initSolving(m_solveAlgoCombo->currentData().toString());
    m_timer->start();
    updateUIStates();
}

void MainWindow::onInstantSolveClicked()
{
    m_timer->stop();
    m_model->solveInstant(m_solveAlgoCombo->currentData().toString());
    updateUIStates();
}

void MainWindow::onPlayPauseClicked()
{
    if (m_timer->isActive()) {
        m_timer->stop();
        m_statusLabel->setText("Status: Paused");
    } else {
        if (m_model->isGenerating() || m_model->isSolving()) {
            m_timer->start();
            m_statusLabel->setText("Status: Running...");
        }
    }
    updateUIStates();
}

void MainWindow::onStepClicked()
{
    m_timer->stop();
    if (m_model->isGenerating()) {
        m_model->stepGeneration();
    } else if (m_model->isSolving()) {
        m_model->stepSolving();
    }
    updateUIStates();
}

void MainWindow::onClearPathClicked()
{
    m_timer->stop();
    m_model->clearPathOnly();
    m_statusLabel->setText("Status: Paths Cleared");
    updateUIStates();
}

void MainWindow::onClearAllClicked()
{
    m_timer->stop();
    m_model->clearAll();
    m_statusLabel->setText("Status: Grid Cleared");
    updateUIStates();
}

void MainWindow::onResetEmptyClicked()
{
    m_timer->stop();
    m_model->resetToEmpty();
    m_statusLabel->setText("Status: Reset to Empty Grid");
    updateUIStates();
}

void MainWindow::onTimerTick()
{
    bool continues = false;
    if (m_model->isGenerating()) {
        const int steps = generationStepsPerTick();
        for (int i = 0; i < steps; ++i) {
            continues = m_model->stepGeneration();
            if (!continues) {
                break;
            }
        }
    } else if (m_model->isSolving()) {
        const int steps = solvingStepsPerTick();
        for (int i = 0; i < steps; ++i) {
            continues = m_model->stepSolving();
            if (!continues) {
                break;
            }
        }
    }

    if (!continues) {
        m_timer->stop();
        updateUIStates();
    }
}

void MainWindow::onSpeedChanged(int value)
{
    const int solveSteps = solvingStepsPerTick();
    if (solveSteps > 1) {
        m_speedValLabel->setText(QString("%1 ms x%2").arg(value).arg(solveSteps));
    } else {
        m_speedValLabel->setText(QString("%1 ms").arg(value));
    }
    m_timer->setInterval(value);
}

// A short delay means the user wants speed, but the timer cannot fire much
// faster than every few milliseconds, so short delays do more work per tick
// instead.
int MainWindow::speedMultiplier() const
{
    if (!m_speedSlider) {
        return 1;
    }

    const int delay = m_speedSlider->value();
    if (delay <= 5) return 32;
    if (delay <= 10) return 24;
    if (delay <= 20) return 16;
    if (delay <= 40) return 8;
    if (delay <= 80) return 4;
    if (delay <= 140) return 2;
    return 1;
}

int MainWindow::solvingStepsPerTick() const
{
    return speedMultiplier() * std::max(1, m_model->solverStepScale());
}

// Generators whose single step is a tiny change (random walks, for instance)
// declare a scale so they animate at a watchable rate.
int MainWindow::generationStepsPerTick() const
{
    return speedMultiplier() * std::max(1, m_model->generatorStepScale());
}

void MainWindow::applySeed()
{
    if (!m_fixedSeedCheck->isChecked()) {
        m_seedSpin->setValue(QRandomGenerator::global()->bounded(1, 1000000));
    }
    m_model->setSeed(static_cast<quint32>(m_seedSpin->value()));
}

void MainWindow::onSizeChanged()
{
    // Prevent size changes while running
    if (m_model->isGenerating() || m_model->isSolving()) {
        return;
    }

    int w = m_widthSpin->value();
    int h = m_heightSpin->value();

    // Force odd values
    if (w % 2 == 0) {
        w++;
        m_widthSpin->setValue(w);
    }
    if (h % 2 == 0) {
        h++;
        m_heightSpin->setValue(h);
    }

    m_model->setSize(w, h);
    m_statusLabel->setText(QString("Grid resized to %1 x %2").arg(w).arg(h));

    // Resizing discards the maze, so there is nothing left to solve.
    updateUIStates();
}

void MainWindow::updateStatus(const QString& status)
{
    m_statusLabel->setText(QString("Status: %1").arg(status));
}

void MainWindow::updateUIStates()
{
    bool isRunning = m_timer->isActive();
    bool isSimulating = m_model->isGenerating() || m_model->isSolving();
    bool canSolve = m_model->hasGeneratedMaze() && !isSimulating;

    // Disable configurations while simulating
    m_widthSpin->setEnabled(!isSimulating);
    m_heightSpin->setEnabled(!isSimulating);
    m_genAlgoCombo->setEnabled(!isSimulating);
    m_seedSpin->setEnabled(!isSimulating);
    m_newSeedBtn->setEnabled(!isSimulating);
    m_fixedSeedCheck->setEnabled(!isSimulating);
    m_solveAlgoCombo->setEnabled(canSolve);

    // Generate becomes Cancel while an animated generation is in progress.
    m_generateBtn->setEnabled(!m_model->isSolving());
    m_generateBtn->setText(m_model->isGenerating() ? "Cancel" : "Generate");
    m_instantGenBtn->setEnabled(!isSimulating);
    // Solve becomes Cancel while an animated solve is in progress.
    m_solveBtn->setEnabled(m_model->isSolving() || canSolve);
    m_solveBtn->setText(m_model->isSolving() ? "Cancel" : "Solve");
    m_instantSolveBtn->setEnabled(canSolve);

    // Clear buttons disabled when running
    m_clearPathBtn->setEnabled(!isRunning);
    m_clearAllBtn->setEnabled(!isRunning);
    m_resetEmptyBtn->setEnabled(!isRunning);

    // Play/Pause button state
    if (isSimulating) {
        m_playPauseBtn->setEnabled(true);
        m_stepBtn->setEnabled(!isRunning);
        if (isRunning) {
            m_playPauseBtn->setText("Pause");
        } else {
            m_playPauseBtn->setText("Resume");
        }
    } else {
        m_playPauseBtn->setEnabled(false);
        m_playPauseBtn->setText("Pause");
        m_stepBtn->setEnabled(false);
    }
}
