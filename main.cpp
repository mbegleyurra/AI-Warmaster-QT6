#include <QApplication>
#include <QGraphicsEllipseItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QPen>
#include <QBrush>
#include <QRandomGenerator>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QVector>
#include <QString>
#include <QFont>
#include <QWidget>
#include <QSpinBox>
#include <QDialog>
#include <QScrollArea>
#include <cmath>

struct UnitType {
    QString name;
    int cost;
    int stands;
    double move;
    int maxHpPerStand;
    int hitTarget;
    int woundTarget;
    int attacks;
    int damage;
    int saveTarget;
    double meleeRange;
    double shootRange;
    int shootAttacks;
    double baseRadius;
};

struct Unit {
    int id;
    int unitId;
    UnitType type;
    QString owner;
    double x;
    double y;
    int hp;
    bool hasMoved = false;
    bool hasAttacked = false;

    bool isAlive() const {
        return hp > 0;
    }

    void resetTurn() {
        hasMoved = false;
        hasAttacked = false;
    }

    QString shortName() const {
        return (owner == "Player 1" ? "P1-" : "P2-") + QString::number(id);
    }

    QString details() const {
        return QString("%1 %2  HP %3/%4  Pos (%.0f,%.0f)  Move %.0f  Att %5  Hit %6+  Wound %7+  Save %8+")
                .arg(shortName())
                .arg(type.name)
                .arg(hp)
                .arg(type.maxHpPerStand)
                .arg(type.attacks)
                .arg(type.hitTarget)
                .arg(type.woundTarget)
                .arg(type.saveTarget)
                .arg(x)
                .arg(y)
                .arg(type.move);
    }
};

struct Player {
    QString name;
    QVector<Unit*> army;

    explicit Player(const QString& n) : name(n) {}

    bool hasLivingUnits() const {
        for (Unit* unit : army) {
            if (unit->isAlive()) return true;
        }
        return false;
    }

    QVector<Unit*> livingUnits() const {
        QVector<Unit*> result;
        for (Unit* unit : army) {
            if (unit->isAlive()) result.push_back(unit);
        }
        return result;
    }
};

class GameWindow;

class GameBoardView : public QGraphicsView {
public:
    explicit GameBoardView(GameWindow* game, QWidget* parent = nullptr)
        : QGraphicsView(parent), gameWindow(game) {}

protected:
    void mousePressEvent(QMouseEvent* event) override;

private:
    GameWindow* gameWindow;
};

class UnitSelectionDialog : public QDialog {
public:
    UnitSelectionDialog(const UnitType& f, const UnitType& a, QWidget* parent = nullptr)
        : QDialog(parent), fighters(f), archers(a) {
        setWindowTitle("Select Army (up to 1000 points)");
        setMinimumWidth(350);
        setMinimumWidth(400);

        auto* layout = new QVBoxLayout(this);

        auto* fLayout = new QHBoxLayout;
        fLayout->addWidget(new QLabel("Fighters (cost " + QString::number(f.cost) + " each):"));
        fightersSpin = new QSpinBox;
        fightersSpin->setRange(0, 1000 / f.cost);
        fLayout->addWidget(fightersSpin);
        layout->addLayout(fLayout);

        auto* aLayout = new QHBoxLayout;
        aLayout->addWidget(new QLabel("Archers (cost " + QString::number(a.cost) + " each):"));
        archersSpin = new QSpinBox;
        archersSpin->setRange(0, 1000 / a.cost);
        aLayout->addWidget(archersSpin);
        layout->addLayout(aLayout);

        costLabel = new QLabel("Total cost: 0 / 1000");
        layout->addWidget(costLabel);

        okButton = new QPushButton("OK");
        okButton->setEnabled(false);
        layout->addWidget(okButton);

        connect(fightersSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &UnitSelectionDialog::updateCost);
        connect(archersSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &UnitSelectionDialog::updateCost);
        connect(okButton, &QPushButton::clicked, this, &QDialog::accept);

        updateCost();
    }

    int getNumFighters() const { return fightersSpin->value(); }
    int getNumArchers() const { return archersSpin->value(); }

private:
    const UnitType& fighters;
    const UnitType& archers;
    QSpinBox* fightersSpin;
    QSpinBox* archersSpin;
    QLabel* costLabel;
    QPushButton* okButton;

    void updateCost() {
        int cost = fightersSpin->value() * fighters.cost + archersSpin->value() * archers.cost;
        costLabel->setText("Total cost: " + QString::number(cost) + " / 1000");
        okButton->setEnabled(cost <= 1000 && cost > 0);
    }
};

class UnitRosterDialog : public QDialog {
public:
    UnitRosterDialog(const QVector<Unit*>& units, const QString& playerName, QWidget* parent = nullptr) : QDialog(parent) {
        setWindowTitle("Units for " + playerName);
        setFixedWidth(400);
        setMaximumHeight(500);

        auto* mainLayout = new QVBoxLayout(this);

        auto* scrollArea = new QScrollArea;
        scrollArea->setWidgetResizable(true);
        scrollArea->setMaximumHeight(400);

        auto* content = new QWidget;
        auto* contentLayout = new QVBoxLayout(content);

        for (Unit* unit : units) {
            QLabel* label = new QLabel(
                QString("%1  %2  HP %3/%4  Moved=%5  Attacked=%6")
                    .arg(unit->shortName())
                    .arg(unit->type.name)
                    .arg(unit->hp)
                    .arg(unit->type.maxHpPerStand)
                    .arg(unit->hasMoved ? "Yes" : "No")
                    .arg(unit->hasAttacked ? "Yes" : "No")
            );
            label->setWordWrap(true);
            contentLayout->addWidget(label);
        }

        contentLayout->addStretch();
        scrollArea->setWidget(content);

        mainLayout->addWidget(scrollArea);

        auto* closeButton = new QPushButton("Close");
        connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
        mainLayout->addWidget(closeButton);
    }
};

class GameWindow : public QMainWindow {
public:
    GameWindow(int nf1, int na1, int nf2, int na2) : 
        player1("Player 1"), player2("Player 2"),
        numFightersP1(nf1), numArchersP1(na1), numFightersP2(nf2), numArchersP2(na2) {
        fighters = {"Fighters", 50, 3, 120.0, 1, 4, 4, 1, 1, 5, 36.0, 0.0, 0, 20.0};
        archers  = {"Archers",  60, 3, 120.0, 1, 4, 4, 1, 1, 5, 36.0, 200.0, 1, 20.0};

        currentPlayer = &player1;
        otherPlayer = &player2;

        setupGame();
        buildUi();
        startTurn();
        refreshAll();
    }

    ~GameWindow() override {
        qDeleteAll(allUnits);
    }

    void handleBoardClick(const QPointF& scenePos) {
        if (!inBounds(scenePos.x(), scenePos.y())) {
            setInfo("Click inside the tabletop area.");
            return;
        }

        Unit* clickedUnit = findUnitAt(scenePos.x(), scenePos.y());

        if (selectedUnit == nullptr) {
            if (clickedUnit == nullptr) {
                setInfo("Select one of your units first.");
                return;
            }
            if (clickedUnit->owner != currentPlayer->name) {
                setInfo("That is not your unit.");
                return;
            }
            selectedUnit = clickedUnit;
            setInfo("Selected " + selectedUnit->shortName() + ". Click anywhere within the move circle, or click an enemy in melee range.");
            refreshAll();
            return;
        }

        if (clickedUnit != nullptr && clickedUnit->owner == currentPlayer->name) {
            if (currentMovingUnitId != -1 && currentMovingUnitId != clickedUnit->unitId) {
                if (!finalizeUnit(currentMovingUnitId)) {
                    setInfo("Current unit must maintain cohesion before selecting a new unit.");
                    return;
                }
                currentMovingUnitId = -1;
            }
            selectedUnit = clickedUnit;
            setInfo("Selected " + selectedUnit->shortName() + ".");
            refreshAll();
            return;
        }

        if (clickedUnit != nullptr && clickedUnit->owner == otherPlayer->name) {
            attemptAttack(selectedUnit, clickedUnit);
        } else {
            attemptMove(selectedUnit, scenePos.x(), scenePos.y());
        }

        refreshAll();

        if (!player1.hasLivingUnits() || !player2.hasLivingUnits()) {
            announceWinner();
        }
    }

private:
    static constexpr double BOARD_WIDTH = 820.0;
    static constexpr double BOARD_HEIGHT = 620.0;

    UnitType fighters;
    UnitType archers;

    Player player1;
    Player player2;
    Player* currentPlayer = nullptr;
    Player* otherPlayer = nullptr;

    int numFightersP1;
    int numArchersP1;
    int numFightersP2;
    int numArchersP2;

    QVector<Unit*> allUnits;
    Unit* selectedUnit = nullptr;
    int currentMovingUnitId = -1;

    int nextUnitId = 1;
    int turnNumber = 1;

    QWidget* central = nullptr;
    GameBoardView* boardView = nullptr;
    QGraphicsScene* scene = nullptr;
    QLabel* titleLabel = nullptr;
    QLabel* turnLabel = nullptr;
    QLabel* selectedLabel = nullptr;
    QLabel* infoLabel = nullptr;
    QTextEdit* logBox = nullptr;
    QPushButton* endTurnButton = nullptr;
    QPushButton* viewUnitsButton = nullptr;

    void setupGame() {
        double unitsPerRow = 5;
        double rowHeight = 80.0;

        int unitCountP1 = 0;
        double x1 = 80.0;
        double y1 = 480.0;
        
        for (int i = 0; i < numFightersP1; ++i) {
            if (unitCountP1 > 0 && unitCountP1 % (int)unitsPerRow == 0) {
                x1 = 80.0;
                y1 -= rowHeight;
            }
            addUnit(player1, fighters, x1, y1);
            x1 += 140.0;
            unitCountP1++;
        }
        
        for (int i = 0; i < numArchersP1; ++i) {
            if (unitCountP1 > 0 && unitCountP1 % (int)unitsPerRow == 0) {
                x1 = 80.0;
                y1 -= rowHeight;
            }
            addUnit(player1, archers, x1, y1);
            x1 += 140.0;
            unitCountP1++;
        }

        int unitCountP2 = 0;
        double x2 = 80.0;
        double y2 = 140.0;
        
        for (int i = 0; i < numFightersP2; ++i) {
            if (unitCountP2 > 0 && unitCountP2 % (int)unitsPerRow == 0) {
                x2 = 80.0;
                y2 += rowHeight;
            }
            addUnit(player2, fighters, x2, y2);
            x2 += 140.0;
            unitCountP2++;
        }
        
        for (int i = 0; i < numArchersP2; ++i) {
            if (unitCountP2 > 0 && unitCountP2 % (int)unitsPerRow == 0) {
                x2 = 80.0;
                y2 += rowHeight;
            }
            addUnit(player2, archers, x2, y2);
            x2 += 140.0;
            unitCountP2++;
        }
    }

    void addUnit(Player& player, const UnitType& type, double x, double y) {
        int currentUnitId = nextUnitId++;
        for (int s = 0; s < type.stands; ++s) {
            double sx = x + s * 40.0;
            double sy = y;
            Unit* unit = new Unit{nextUnitId++, currentUnitId, type, player.name, sx, sy, type.maxHpPerStand};
            player.army.push_back(unit);
            allUnits.push_back(unit);
        }
    }

    void buildUi() {
        central = new QWidget(this);
        setCentralWidget(central);
        setWindowTitle("Qt6 Free-Movement Tabletop Tactics");
        resize(1240, 760);

        auto* root = new QHBoxLayout(central);
        root->setContentsMargins(16, 16, 16, 16);
        root->setSpacing(16);

        scene = new QGraphicsScene(0, 0, BOARD_WIDTH, BOARD_HEIGHT, this);
        boardView = new GameBoardView(this, central);
        boardView->setScene(scene);
        boardView->setFixedSize(int(BOARD_WIDTH) + 4, int(BOARD_HEIGHT) + 4);
        boardView->setRenderHint(QPainter::Antialiasing, true);
        boardView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        boardView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        auto* sidePanel = new QWidget(central);
        sidePanel->setFixedWidth(360);
        auto* sideLayout = new QVBoxLayout(sidePanel);
        sideLayout->setSpacing(10);

        titleLabel = new QLabel("Qt6 Tabletop Tactics", sidePanel);
        QFont titleFont;
        titleFont.setPointSize(18);
        titleFont.setBold(true);
        titleLabel->setFont(titleFont);

        turnLabel = new QLabel(sidePanel);
        selectedLabel = new QLabel(sidePanel);
        selectedLabel->setWordWrap(true);
        infoLabel = new QLabel(sidePanel);
        infoLabel->setWordWrap(true);
        infoLabel->setMinimumHeight(70);
        infoLabel->setStyleSheet("border: 1px solid #666; padding: 8px; background: #f3f3f3;");

        viewUnitsButton = new QPushButton("View Units", sidePanel);
        connect(viewUnitsButton, &QPushButton::clicked, this, [this]() {
            UnitRosterDialog dialog(currentPlayer->livingUnits(), currentPlayer->name, this);
            dialog.exec();
        });

        endTurnButton = new QPushButton("End Turn", sidePanel);
        connect(endTurnButton, &QPushButton::clicked, this, [this]() {
            endTurn();
        });

        auto* logTitle = new QLabel("Combat Log", sidePanel);
        logTitle->setStyleSheet("font-weight: bold;");

        logBox = new QTextEdit(sidePanel);
        logBox->setReadOnly(true);
        logBox->setMinimumHeight(260);

        sideLayout->addWidget(titleLabel);
        sideLayout->addWidget(turnLabel);
        sideLayout->addWidget(selectedLabel);
        sideLayout->addWidget(infoLabel);
        sideLayout->addWidget(viewUnitsButton);
        sideLayout->addWidget(endTurnButton);
        sideLayout->addWidget(logTitle);
        sideLayout->addWidget(logBox, 1);

        root->addWidget(boardView);
        root->addWidget(sidePanel);
    }

    void startTurn() {
        for (Unit* unit : currentPlayer->livingUnits()) {
            unit->resetTurn();
        }
        selectedUnit = nullptr;
        appendLog(QString("=== Turn %1 - %2 ===").arg(turnNumber).arg(currentPlayer->name));
        setInfo("Select one of your units, then click anywhere within its move radius. Click an enemy base to make a melee attack.");
    }

    void endTurn() {
        if (!player1.hasLivingUnits() || !player2.hasLivingUnits()) {
            return;
        }

        if (!finalizeUnit(currentMovingUnitId)) {
            setInfo("Current unit must maintain cohesion before ending turn.");
            return;
        }
        currentMovingUnitId = -1;

        Player* temp = currentPlayer;
        currentPlayer = otherPlayer;
        otherPlayer = temp;
        turnNumber++;
        startTurn();
        refreshAll();
    }

    bool checkCohesion(int unitId) const {
        QVector<Unit*> unitStands;
        for (Unit* u : allUnits) {
            if (u->unitId == unitId && u->isAlive()) {
                unitStands.append(u);
            }
        }
        if (unitStands.size() <= 1) return true;

        for (Unit* u : unitStands) {
            bool connected = false;
            for (Unit* v : unitStands) {
                if (u == v) continue;
                double dx = u->x - v->x;
                double dy = u->y - v->y;
                double dist = std::sqrt(dx * dx + dy * dy);
                if (dist <= 50.0) {
                    connected = true;
                    break;
                }
            }
            if (!connected) return false;
        }
        return true;
    }

    bool checkOverlaps(Unit* moving, double newX, double newY) const {
        for (Unit* other : allUnits) {
            if (other == moving || !other->isAlive()) continue;
            double dx = moving->x - other->x;
            double dy = moving->y - other->y;
            double dist = std::sqrt(dx * dx + dy * dy);
            if (dist < 30.0) {
                return true;
            }
        }
        return false;
    }

    void snapToUnit(Unit* moving, const QVector<Unit*>& unitStands) {
        if (unitStands.size() <= 1) return;

        Unit* target = nullptr;
        double closest = 100.0;
        for (Unit* u : unitStands) {
            if (u == moving) continue;
            double dx = moving->x - u->x;
            double dy = moving->y - u->y;
            double dist = std::sqrt(dx * dx + dy * dy);
            if (dist < closest) {
                closest = dist;
                target = u;
            }
        }

        if (target && closest <= 60.0) {
            int index = 0;
            for (int i = 0; i < unitStands.size(); ++i) {
                if (unitStands[i] == moving) {
                    index = i;
                    break;
                }
            }

            if (index == 0) {
                moving->x = target->x - 40.0;
                moving->y = target->y;
            } else if (index == 1) {
                moving->x = target->x;
                moving->y = target->y;
            } else {
                moving->x = target->x + 40.0;
                moving->y = target->y;
            }
        }
    }

    bool finalizeUnit(int unitId) {
        if (unitId == -1) return true;
        if (!checkCohesion(unitId)) {
            return false;
        }
        return true;
    }

    void attemptMove(Unit* unit, double newX, double newY) {
        if (unit->owner != currentPlayer->name) {
            setInfo("That is not your unit.");
            return;
        }
        if (unit->hasMoved) {
            setInfo("That stand already moved this turn.");
            return;
        }

        if (currentMovingUnitId != -1 && currentMovingUnitId != unit->unitId) {
            if (!finalizeUnit(currentMovingUnitId)) {
                setInfo("Previous unit must maintain cohesion. Cannot switch units.");
                return;
            }
        }

        currentMovingUnitId = unit->unitId;

        double moveDistance = distance(unit->x, unit->y, newX, newY);
        if (moveDistance > unit->type.move) {
            setInfo(QString("Too far. %1 can move up to %.0f pixels.").arg(unit->shortName()).arg(unit->type.move));
            return;
        }
        if (!positionFits(unit, newX, newY)) {
            setInfo("That position is blocked or too close to another unit/base.");
            return;
        }

        unit->x = newX;
        unit->y = newY;

        QVector<Unit*> unitStands;
        for (Unit* u : allUnits) {
            if (u->unitId == unit->unitId && u->isAlive()) {
                unitStands.append(u);
            }
        }
        snapToUnit(unit, unitStands);

        unit->hasMoved = true;

        appendLog(QString("%1 moved to (%.0f, %.0f)").arg(unit->shortName()).arg(unit->x).arg(unit->y));
        setInfo(unit->shortName() + " moved.");
    }

    void attemptAttack(Unit* attacker, Unit* target) {
        if (attacker->owner != currentPlayer->name) {
            setInfo("That is not your unit.");
            return;
        }
        if (target->owner != otherPlayer->name) {
            setInfo("You can only attack enemy units.");
            return;
        }
        if (attacker->hasAttacked) {
            setInfo("That unit already attacked this turn.");
            return;
        }

        double maxMeleeDistance = attacker->type.baseRadius + target->type.baseRadius + attacker->type.meleeRange;
        if (distance(attacker->x, attacker->y, target->x, target->y) > maxMeleeDistance) {
            setInfo("Target is out of melee range.");
            return;
        }

        resolveAttack(attacker, target);
        attacker->hasAttacked = true;

        if (!target->isAlive()) {
            appendLog(target->shortName() + " was destroyed!");
            if (selectedUnit == target) {
                selectedUnit = nullptr;
            }
        }

        setInfo(attacker->shortName() + " attacked " + target->shortName() + ".");
    }

    void resolveAttack(Unit* attacker, Unit* target) {
        double dist = distance(attacker->x, attacker->y, target->x, target->y);
        double radii = attacker->type.baseRadius + target->type.baseRadius;
        bool isShooting = dist > radii + attacker->type.meleeRange;

        QString attackType = isShooting ? "shoots at" : "attacks";
        appendLog(attacker->shortName() + " " + attackType + " " + target->shortName());

        int numAttacks = isShooting ? attacker->type.shootAttacks : attacker->type.attacks;

        int hits = 0;
        for (int i = 1; i <= numAttacks; ++i) {
            int roll = d6();
            bool success = roll >= attacker->type.hitTarget;
            appendLog(QString("  Hit roll %1: %2 -> %3").arg(i).arg(roll).arg(success ? "HIT" : "MISS"));
            if (success) hits++;
        }

        int wounds = 0;
        for (int i = 1; i <= hits; ++i) {
            int roll = d6();
            bool success = roll >= attacker->type.woundTarget;
            appendLog(QString("  Wound roll %1: %2 -> %3").arg(i).arg(roll).arg(success ? "WOUND" : "FAIL"));
            if (success) wounds++;
        }

        int unsaved = 0;
        for (int i = 1; i <= wounds; ++i) {
            int roll = d6();
            bool saved = roll >= target->type.saveTarget;
            appendLog(QString("  Save roll %1: %2 -> %3").arg(i).arg(roll).arg(saved ? "SAVED" : "FAILED"));
            if (!saved) unsaved++;
        }

        int damage = unsaved * attacker->type.damage;
        target->hp -= damage;
        if (target->hp < 0) target->hp = 0;

        appendLog(QString("  Unsaved wounds: %1").arg(unsaved));
        appendLog(QString("  Damage dealt: %1").arg(damage));
        appendLog(QString("  %1 HP: %2/%3").arg(target->shortName()).arg(target->hp).arg(target->type.maxHpPerStand));
    }

    void refreshAll() {
        refreshLabels();
        refreshRoster();
        refreshScene();
    }

    void refreshLabels() {
        turnLabel->setText(QString("Current Turn: %1 (Turn %2)").arg(currentPlayer->name).arg(turnNumber));
        if (selectedUnit == nullptr) {
            selectedLabel->setText("Selected Unit: none");
        } else {
            selectedLabel->setText("Selected Unit: " + selectedUnit->details());
        }
    }

    void refreshRoster() {
        // Roster now shown in separate dialog
    }

    void refreshScene() {
        scene->clear();

        scene->addRect(0, 0, BOARD_WIDTH, BOARD_HEIGHT, QPen(QColor("#222222"), 2), QBrush(QColor("#91b66b")));

        for (int x = 40; x < int(BOARD_WIDTH); x += 80) {
            scene->addLine(x, 0, x, BOARD_HEIGHT, QPen(QColor(255, 255, 255, 35), 1, Qt::DashLine));
        }
        for (int y = 40; y < int(BOARD_HEIGHT); y += 80) {
            scene->addLine(0, y, BOARD_WIDTH, y, QPen(QColor(255, 255, 255, 35), 1, Qt::DashLine));
        }

        if (selectedUnit != nullptr && selectedUnit->isAlive()) {
            double r = selectedUnit->type.move;
            scene->addEllipse(selectedUnit->x - r, selectedUnit->y - r, 2 * r, 2 * r,
                              QPen(QColor("deepskyblue"), 2, Qt::DashLine), QBrush(Qt::NoBrush));

            double meleeR = selectedUnit->type.baseRadius + selectedUnit->type.meleeRange;
            scene->addEllipse(selectedUnit->x - meleeR, selectedUnit->y - meleeR, 2 * meleeR, 2 * meleeR,
                              QPen(QColor("crimson"), 1, Qt::DotLine), QBrush(Qt::NoBrush));
        }

        for (Unit* unit : allUnits) {
            if (!unit->isAlive()) continue;

            bool isSelected = (unit == selectedUnit);
            bool attackable = selectedUnit != nullptr && unit->owner == otherPlayer->name && canAttack(selectedUnit, unit);

            QColor fillColor = unit->owner == "Player 1" ? QColor("#2244aa") : QColor("#aa3333");
            QColor ringColor = QColor("#222222");
            int ringWidth = 2;

            if (isSelected) {
                ringColor = QColor("gold");
                ringWidth = 4;
            } else if (attackable) {
                ringColor = QColor("crimson");
                ringWidth = 3;
            }

            scene->addRect(unit->x - 20, unit->y - 10, 40, 20,
                            QPen(ringColor, ringWidth), QBrush(fillColor));

            auto* nameText = scene->addText(QString("%1\nHP %2").arg(unit->shortName()).arg(unit->hp));
            nameText->setDefaultTextColor(Qt::white);
            nameText->setPos(unit->x - 18, unit->y - 16);
        }
    }

    Unit* findUnitAt(double x, double y) const {
        for (int i = allUnits.size() - 1; i >= 0; --i) {
            Unit* unit = allUnits[i];
            if (!unit->isAlive()) continue;
            if (x >= unit->x - 20 && x <= unit->x + 20 && y >= unit->y - 10 && y <= unit->y + 10) {
                return unit;
            }
        }
        return nullptr;
    }

    bool positionFits(Unit* moving, double newX, double newY) const {
        if (!inBounds(newX, newY, moving->type.baseRadius)) {
            return false;
        }

        for (Unit* other : allUnits) {
            if (other == moving || !other->isAlive()) continue;
            double minDist = moving->type.baseRadius + other->type.baseRadius + 4.0;
            if (distance(newX, newY, other->x, other->y) < minDist) {
                return false;
            }
        }
        return true;
    }

    bool canAttack(Unit* attacker, Unit* target) const {
        if (attacker == nullptr || target == nullptr) return false;
        if (attacker->owner != currentPlayer->name) return false;
        if (target->owner != otherPlayer->name) return false;
        if (attacker->hasAttacked) return false;

        double dist = distance(attacker->x, attacker->y, target->x, target->y);
        double radii = attacker->type.baseRadius + target->type.baseRadius;

        bool inMelee = dist <= radii + attacker->type.meleeRange;
        bool inShoot = attacker->type.shootRange > 0 && dist <= radii + attacker->type.shootRange;

        return inMelee || inShoot;
    }

    bool inBounds(double x, double y, double radius = 0.0) const {
        return x - radius >= 0 && x + radius <= BOARD_WIDTH && y - radius >= 0 && y + radius <= BOARD_HEIGHT;
    }

    double distance(double x1, double y1, double x2, double y2) const {
        double dx = x1 - x2;
        double dy = y1 - y2;
        return std::sqrt(dx * dx + dy * dy);
    }

    int d6() const {
        return QRandomGenerator::global()->bounded(1, 7);
    }

    void setInfo(const QString& message) {
        infoLabel->setText(message);
    }

    void appendLog(const QString& message) {
        logBox->append(message);
    }

    void announceWinner() {
        QString winner = player1.hasLivingUnits() ? player1.name : player2.name;
        QMessageBox::information(this, "Game Over", winner + " wins!");
    }

    friend class GameBoardView;
};

void GameBoardView::mousePressEvent(QMouseEvent* event) {
    QPointF scenePos = mapToScene(event->pos());
    gameWindow->handleBoardClick(scenePos);
    QGraphicsView::mousePressEvent(event);
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    UnitType fighters = {"Fighters", 50, 3, 120.0, 1, 4, 4, 1, 1, 5, 36.0, 0.0, 0, 18.0};
    UnitType archers  = {"Archers",  60, 3, 120.0, 1, 4, 4, 1, 1, 5, 36.0, 200.0, 1, 18.0};

    UnitSelectionDialog dialog1(fighters, archers);
    dialog1.setWindowTitle("Select Army for Player 1");
    if (dialog1.exec() != QDialog::Accepted) return 0;

    int f1 = dialog1.getNumFighters();
    int a1 = dialog1.getNumArchers();

    UnitSelectionDialog dialog2(fighters, archers);
    dialog2.setWindowTitle("Select Army for Player 2");
    if (dialog2.exec() != QDialog::Accepted) return 0;

    int f2 = dialog2.getNumFighters();
    int a2 = dialog2.getNumArchers();

    GameWindow window(f1, a1, f2, a2);
    window.show();
    return app.exec();
}
