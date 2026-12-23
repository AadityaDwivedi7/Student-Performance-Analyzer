#include "mainwindow.h"
#include "logindialog.h"

#include <algorithm>

#include <QAction>
#include <QCloseEvent>
#include <QCollator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPair>
#include <QPaintEvent>
#include <QHelpEvent>
#include <QVector>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTextStream>
#include <QToolTip>
#include <QVBoxLayout>


class BarChart : public QWidget
{
public:
    struct Bar {
        QString label;
        double value;
        QColor color;
    };

    explicit BarChart(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(220);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setBars(const QVector<Bar> &bars)
    {
        m_bars = bars;

        setMinimumWidth(m_bars.isEmpty() ? 0 : int(kLeft + kRight + m_bars.size() * kMinSlot));
        updateGeometry();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor text = palette().color(QPalette::WindowText);
        QColor grid = text;
        grid.setAlpha(45);
        const QFontMetrics fm(font());

        if (m_bars.isEmpty()) {
            QColor dim = text;
            dim.setAlpha(140);
            p.setPen(dim);
            p.drawText(rect(), Qt::AlignCenter, QObject::tr("No data yet"));
            return;
        }

        const Geo g = geometry();


        for (int v = 0; v <= 100; v += 25) {
            const double y = g.plot.bottom() - g.plot.height() * v / 100.0;
            p.setPen(QPen(v == 0 ? text : grid, 1));
            p.drawLine(QPointF(g.plot.left(), y), QPointF(g.plot.right(), y));
            p.setPen(text);
            p.drawText(QRectF(0, y - fm.height() / 2.0, kLeft - 6, fm.height()),
                       Qt::AlignRight | Qt::AlignVCenter, QString::number(v));
        }

        const double barW = qMin(g.slot * 0.62, 56.0);
        for (int i = 0; i < m_bars.size(); ++i) {
            const Bar &b = m_bars.at(i);
            const double cx = g.plot.left() + g.slot * (i + 0.5);
            const double h = g.plot.height() * qBound(0.0, b.value, 100.0) / 100.0;
            const QRectF r(cx - barW / 2.0, g.plot.bottom() - h, barW, h);

            p.setPen(Qt::NoPen);
            p.setBrush(b.color);
            p.drawRect(r);


            p.setPen(text);
            p.drawText(QRectF(cx - g.slot / 2.0, r.top() - fm.height() - 2, g.slot, fm.height()),
                       Qt::AlignCenter, QString::number(qRound(b.value)));


            if (g.rotated) {
                p.save();
                p.translate(cx, g.plot.bottom() + 8);
                p.rotate(-40);
                p.drawText(QRectF(-kMaxSlanted, 0, kMaxSlanted, fm.height()),
                           Qt::AlignRight | Qt::AlignVCenter,
                           fm.elidedText(b.label, Qt::ElideRight, kMaxSlanted));
                p.restore();
            } else {
                p.drawText(QRectF(cx - g.slot / 2.0, g.plot.bottom() + 4, g.slot, fm.height() + 4),
                           Qt::AlignHCenter | Qt::AlignTop,
                           fm.elidedText(b.label, Qt::ElideRight, int(g.slot) - 4));
            }
        }
    }


    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip && !m_bars.isEmpty()) {
            auto *he = static_cast<QHelpEvent *>(e);
            const Geo g = geometry();
            const int i = int((he->pos().x() - g.plot.left()) / g.slot);
            if (he->pos().x() >= g.plot.left() && i >= 0 && i < m_bars.size()) {
                QToolTip::showText(he->globalPos(),
                                   QStringLiteral("%1: %2%")
                                       .arg(m_bars.at(i).label)
                                       .arg(m_bars.at(i).value, 0, 'f', 1),
                                   this);
            } else {
                QToolTip::hideText();
                e->ignore();
            }
            return true;
        }
        return QWidget::event(e);
    }

private:
    enum { kLeft = 40, kRight = 12, kTop = 24, kMinSlot = 60, kMaxSlanted = 90 };

    struct Geo {
        QRectF plot;
        double slot = 0.0;
        bool rotated = false;
    };

    Geo geometry() const
    {
        const QFontMetrics fm(font());
        int maxLabel = 0;
        for (const Bar &b : m_bars)
            maxLabel = qMax(maxLabel, fm.horizontalAdvance(b.label));

        const double plotW = qMax(1, width() - int(kLeft) - int(kRight));
        Geo g;
        g.slot = m_bars.isEmpty() ? plotW : plotW / m_bars.size();
        g.rotated = maxLabel > g.slot - 6.0;
        const int bottom = g.rotated
                               ? int(qMin(maxLabel, int(kMaxSlanted)) * 0.65) + fm.height() + 8
                               : fm.height() + 12;
        g.plot = QRectF(kLeft, kTop, plotW, qMax(20, height() - int(kTop) - bottom));
        return g;
    }

    QVector<Bar> m_bars;
};

namespace {
enum Column { ColSemester = 0, ColSubject, ColCredits, ColMarks, ColCount };

QColor barColor(double marks)
{
    if (marks < 50.0) return QColor("#d9534f");
    if (marks < 70.0) return QColor("#e69b00");
    if (marks < 85.0) return QColor("#3d7eff");
    return QColor("#2e9e5b");
}


QStringList splitCsvLine(const QString &line, QChar delim)
{
    QStringList fields;
    QString cur;
    bool inQuotes = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (inQuotes) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                    cur += QLatin1Char('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cur += c;
            }
        } else if (c == QLatin1Char('"')) {
            inQuotes = true;
        } else if (c == delim) {
            fields << cur.trimmed();
            cur.clear();
        } else {
            cur += c;
        }
    }
    fields << cur.trimmed();
    return fields;
}

QChar detectDelimiter(const QString &line)
{
    const QList<QChar> candidates = {QLatin1Char(','), QLatin1Char(';'), QLatin1Char('\t')};
    QChar best = QLatin1Char(',');
    int bestCount = -1;
    for (QChar c : candidates) {
        const int n = line.count(c);
        if (n > bestCount) {
            bestCount = n;
            best = c;
        }
    }
    return best;
}

QString normalizeHeader(QString s)
{
    s = s.toLower();
    for (const QChar c : {QLatin1Char(' '), QLatin1Char('_'), QLatin1Char('-'),
                          QLatin1Char('('), QLatin1Char(')'), QLatin1Char('%')})
        s.remove(c);
    return s;
}
}

MainWindow::MainWindow(Database *db, const UserInfo &user, QWidget *parent)
    : QMainWindow(parent)
{
    m_db = db;
    resize(1100, 700);

    createPages();
    createMenus();

    m_userLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_userLabel);

    readSettings();
    analyze();
    startSession(user);
}

void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    QAction *saveAct = fileMenu->addAction(tr("&Save to Database"), this, &MainWindow::saveData);
    saveAct->setShortcut(QKeySequence::Save);
    QAction *reloadAct = fileMenu->addAction(tr("&Reload from Database"), this,
                                             &MainWindow::reloadData);
    reloadAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    fileMenu->addSeparator();
    QAction *importAct = fileMenu->addAction(tr("&Import Student Data (CSV)..."),
                                             this, &MainWindow::importCsv);
    importAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    fileMenu->addSeparator();
    QAction *logoutAct = fileMenu->addAction(tr("Log&out"), this, &MainWindow::logout);
    logoutAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
    QAction *exitAct = fileMenu->addAction(tr("E&xit"), this, &QWidget::close);
    exitAct->setShortcut(QKeySequence::Quit);

    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("&About"), this, &MainWindow::about);
}

void MainWindow::createPages()
{
    m_sidebar = new QListWidget(this);
    m_sidebar->setFixedWidth(210);
    m_sidebar->addItems({tr("Performance Dashboard"),
                         tr("Semester Tracking"),
                         tr("Improvement Suggestions"),
                         tr("SWOT Analysis")});
    m_sidebar->setStyleSheet(
        "QListWidget { font-size: 14px; border: none; background: #2b3445; color: #dfe6f1; }"
        "QListWidget::item { padding: 14px 12px; }"
        "QListWidget::item:selected { background: #3d7eff; color: white; }");

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(makeDashboardPage());
    m_stack->addWidget(makeSemesterPage());
    m_stack->addWidget(makeSuggestionsPage());
    m_stack->addWidget(makeSwotPage());

    connect(m_sidebar, &QListWidget::currentRowChanged,
            m_stack, &QStackedWidget::setCurrentIndex);
    m_sidebar->setCurrentRow(0);

    auto *central = new QWidget(this);
    auto *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_sidebar);
    layout->addWidget(m_stack, 1);
    setCentralWidget(central);
}

QGroupBox *MainWindow::makeCard(const QString &title, QLabel *&valueLabel)
{
    auto *box = new QGroupBox(title, this);
    valueLabel = new QLabel(QStringLiteral("--"), box);
    valueLabel->setAlignment(Qt::AlignCenter);
    valueLabel->setStyleSheet("font-size: 28px; font-weight: bold;");
    auto *l = new QVBoxLayout(box);
    l->addWidget(valueLabel);
    box->setMinimumHeight(84);
    return box;
}

QWidget *MainWindow::makeDashboardPage()
{
    auto *page = new QWidget(this);
    auto *v = new QVBoxLayout(page);

    auto *title = new QLabel(tr("Performance Dashboard"), page);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");
    v->addWidget(title);

    auto *grid = new QGridLayout;
    grid->addWidget(makeCard(tr("Overall Percentage"), m_overallLabel), 0, 0);
    grid->addWidget(makeCard(tr("CGPA (approx.)"), m_cgpaLabel), 0, 1);
    grid->addWidget(makeCard(tr("Subjects Tracked"), m_subjectsLabel), 1, 0);
    grid->addWidget(makeCard(tr("Weakest Subject"), m_weakestLabel), 1, 1);
    v->addLayout(grid);

    auto *charts = new QHBoxLayout;


    auto *subjectBox = new QGroupBox(tr("Marks by Subject (%)"), page);
    auto *subjectLayout = new QVBoxLayout(subjectBox);
    m_subjectChart = new BarChart;
    auto *scroll = new QScrollArea(subjectBox);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(m_subjectChart);
    subjectLayout->addWidget(scroll);


    auto *semesterBox = new QGroupBox(tr("Average Marks by Semester (%)"), page);
    auto *semesterLayout = new QVBoxLayout(semesterBox);
    m_semesterChart = new BarChart(semesterBox);
    semesterLayout->addWidget(m_semesterChart);

    charts->addWidget(subjectBox, 3);
    charts->addWidget(semesterBox, 2);
    v->addLayout(charts, 1);

    auto *legend = new QLabel(
        tr("<span style='color:#d9534f'>&#9632;</span> below 50 &nbsp;&nbsp;"
           "<span style='color:#e69b00'>&#9632;</span> 50-69 &nbsp;&nbsp;"
           "<span style='color:#3d7eff'>&#9632;</span> 70-84 &nbsp;&nbsp;"
           "<span style='color:#2e9e5b'>&#9632;</span> 85 and above"
           " &nbsp;&nbsp;(hover over a bar for details)"), page);
    legend->setTextFormat(Qt::RichText);
    legend->setStyleSheet("color: gray;");
    v->addWidget(legend);
    return page;
}

QWidget *MainWindow::makeSemesterPage()
{
    auto *page = new QWidget(this);
    auto *v = new QVBoxLayout(page);

    auto *title = new QLabel(tr("Semester Tracking"), page);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");
    v->addWidget(title);

    m_semesterTable = new QTableWidget(0, ColCount, page);
    m_semesterTable->setHorizontalHeaderLabels(
        {tr("Semester"), tr("Subject"), tr("Credits"), tr("Marks (%)")});
    m_semesterTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_semesterTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    v->addWidget(m_semesterTable, 1);

    auto *buttons = new QHBoxLayout;
    auto *addBtn = new QPushButton(tr("Add Subject"), page);
    auto *removeBtn = new QPushButton(tr("Remove Selected"), page);
    auto *importBtn = new QPushButton(tr("Import CSV..."), page);
    buttons->addWidget(addBtn);
    buttons->addWidget(removeBtn);
    buttons->addWidget(importBtn);
    buttons->addStretch();
    v->addLayout(buttons);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addSemesterRow);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::removeSemesterRow);
    connect(importBtn, &QPushButton::clicked, this, &MainWindow::importCsv);
    connect(m_semesterTable, &QTableWidget::itemChanged, this, &MainWindow::analyze);
    connect(m_semesterTable, &QTableWidget::itemChanged, this, [this]() { setDirty(true); });
    return page;
}

QWidget *MainWindow::makeSuggestionsPage()
{
    auto *page = new QWidget(this);
    auto *v = new QVBoxLayout(page);

    auto *title = new QLabel(tr("Improvement Suggestions"), page);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");
    v->addWidget(title);

    m_suggestions = new QTextBrowser(page);
    v->addWidget(m_suggestions, 1);
    return page;
}

namespace {

enum Skill { SkAnalytical = 0, SkQuantitative, SkLogical, SkConceptual,
             SkCommunication, SkPractical, SkillTotal };

constexpr unsigned MA = 1u << SkAnalytical;
constexpr unsigned MQ = 1u << SkQuantitative;
constexpr unsigned ML = 1u << SkLogical;
constexpr unsigned MC = 1u << SkConceptual;
constexpr unsigned MM = 1u << SkCommunication;
constexpr unsigned MP = 1u << SkPractical;

QString skillName(int k)
{
    static const char *const names[SkillTotal] = {
                                                   "Analytical Thinking", "Calculation (Quantitative)", "Logical Problem Solving",
                                                   "Conceptual Understanding", "Communication", "Practical Application"};
    return QString::fromLatin1(names[k]);
}

struct SkillRule { const char *keyword; unsigned mask; };


const SkillRule kRules[] = {
    // Quantitative / analytical
    {"math", MQ | MA}, {"calculus", MQ | MA}, {"algebra", MQ}, {"statistic", MQ | MA},
    {"probabil", MQ | MA}, {"numerical", MQ}, {"discrete", MQ | ML}, {"accounting", MQ},
    {"physics", MQ | MC}, {"mechanic", MQ | MC}, {"thermo", MQ | MC}, {"circuit", MQ | MC},
    {"electronic", MQ | MC},
    // Logical / computing
    {"program", ML | MA}, {"coding", ML}, {"algorithm", ML | MA}, {"data structure", ML | MA},
    {"computer", ML | MC}, {"software", ML | MP}, {"database", ML | MC}, {"dbms", ML | MC},
    {"operating system", ML | MC}, {"network", MC}, {"digital", ML | MC}, {"logic", ML},
    {"artificial", MA | ML}, {"machine learning", MA | ML | MQ}, {"data science", MA | MQ},
    {"analytic", MA}, {"analysis", MA}, {"research", MA | MM},
    // Conceptual
    {"chemistry", MC}, {"biology", MC}, {"science", MC}, {"history", MC}, {"geograph", MC},
    {"theory", MC}, {"principle", MC}, {"fundamental", MC}, {"environment", MC},
    {"econom", MA | MC},
    // Communication
    {"english", MM}, {"communication", MM}, {"language", MM}, {"literature", MM},
    {"writing", MM}, {"presentation", MM}, {"soft skill", MM}, {"management", MM | MC},
    {"ethic", MM | MC}, {"humanit", MM | MC}, {"law", MM | MC}, {"sociolog", MM | MC},
    {"psycholog", MM | MC}, {"seminar", MM | MP},
    // Practical
    {"lab", MP}, {"practical", MP}, {"workshop", MP}, {"project", MP | MA},
    {"internship", MP}, {"drawing", MP | MA}, {"graphics", MP | MA}, {"design", MP | MA},
    };


unsigned skillMaskFor(const QString &subject, bool *known)
{
    const QString s = subject.toLower();
    unsigned mask = 0;
    for (const SkillRule &rule : kRules)
        if (s.contains(QLatin1String(rule.keyword)))
            mask |= rule.mask;
    if (known)
        *known = (mask != 0);
    return mask ? mask : MC;
}

const char *const kStrength[SkillTotal] = {
    "Strong analytical thinking: you break problems down and interpret information well",
    "Strong calculation skills: comfortable with numbers, formulas and quantitative work",
    "Strong logical reasoning: good at structured, step-by-step problem solving",
    "Strong conceptual understanding: you grasp theory and underlying principles well",
    "Strong communication: you express ideas clearly in language-based subjects",
    "Strong practical ability: you apply knowledge well in labs and projects"};

const char *const kWeakness[SkillTotal] = {
    "Analytical thinking is weak: practise case studies and breaking problems into parts",
    "Calculation skills are weak: practise numerical problems and revise formulas regularly",
    "Logical problem solving is weak: solve small coding and logic puzzles every day",
    "Conceptual understanding is weak: revisit fundamentals and use concept maps",
    "Communication is weak: practise writing summaries and giving short presentations",
    "Practical application is weak: spend more time on labs, projects and hands-on work"};

const char *const kOpportunity[SkillTotal] = {
    "Analytical thinking is close to strong: solving past-paper analysis questions can lift it",
    "Calculation skills can reach the next level with regular timed numerical practice",
    "Logical reasoning can improve with daily problem solving on coding or puzzle platforms",
    "Conceptual understanding can improve by explaining topics to classmates",
    "Communication can improve through reading, writing and short presentations",
    "Practical skills can improve through more hands-on mini projects"};

const char *const kType[SkillTotal] = {
    "analytical thinker",
    "numerical (calculative) thinker",
    "logical problem solver",
    "theory- and concept-driven learner",
    "language and expression-oriented learner",
    "hands-on, application-oriented learner"};

QString levelFor(double score)
{
    if (score >= 75.0) return QStringLiteral("Strong");
    if (score >= 60.0) return QStringLiteral("Moderate");
    return QStringLiteral("Needs work");
}

QString colorFor(double score)
{
    if (score >= 75.0) return QStringLiteral("#2e9e5b");
    if (score >= 60.0) return QStringLiteral("#e69b00");
    return QStringLiteral("#d9534f");
}

struct SemAgg { double w = 0.0; double c = 0.0; };

void fillBrowser(QTextBrowser *b, const QStringList &items, const QString &emptyText)
{
    if (items.isEmpty()) {
        b->setHtml(QStringLiteral("<p style='color:gray'>") + emptyText.toHtmlEscaped()
                   + QStringLiteral("</p>"));
        return;
    }
    QString html = QStringLiteral("<ul style='margin-left:-18px;'>");
    for (const QString &s : items)
        html += QStringLiteral("<li style='margin-bottom:6px;'>") + s.toHtmlEscaped()
                + QStringLiteral("</li>");
    html += QStringLiteral("</ul>");
    b->setHtml(html);
}

}

QGroupBox *MainWindow::makeSwotBox(const QString &title, const QString &color,
                                   QTextBrowser *&browser)
{
    auto *box = new QGroupBox(title, this);
    box->setStyleSheet(QString("QGroupBox { font-weight: bold; border: 2px solid %1; "
                               "margin-top: 12px; } "
                               "QGroupBox::title { subcontrol-origin: margin; left: 10px; "
                               "color: %1; }").arg(color));
    auto *v = new QVBoxLayout(box);
    browser = new QTextBrowser(box);
    browser->setFrameShape(QFrame::NoFrame);
    v->addWidget(browser);
    return box;
}

QWidget *MainWindow::makeSwotPage()
{
    auto *page = new QWidget(this);
    auto *v = new QVBoxLayout(page);

    auto *title = new QLabel(tr("SWOT Analysis"), page);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");
    v->addWidget(title);

    auto *subtitle = new QLabel(tr("Generated automatically from the student's subjects and marks. "
                                   "Skills are inferred from subject names, so treat it as a guide."),
                                page);
    subtitle->setWordWrap(true);
    subtitle->setStyleSheet("color: gray;");
    v->addWidget(subtitle);

    auto *body = new QHBoxLayout;


    auto *left = new QVBoxLayout;

    auto *skillBox = new QGroupBox(tr("Skill Profile"), page);
    auto *skillLayout = new QVBoxLayout(skillBox);
    for (int k = 0; k < SkillTotal; ++k) {
        auto *row = new QHBoxLayout;
        auto *name = new QLabel(skillName(k), skillBox);
        name->setMinimumWidth(175);
        name->setStyleSheet("font-weight: bold;");
        m_skillBars[k] = new QProgressBar(skillBox);
        m_skillBars[k]->setRange(0, 100);
        m_skillBars[k]->setValue(0);
        row->addWidget(name);
        row->addWidget(m_skillBars[k], 1);
        skillLayout->addLayout(row);

        m_skillNotes[k] = new QLabel(skillBox);
        m_skillNotes[k]->setWordWrap(true);
        m_skillNotes[k]->setStyleSheet("color: gray; font-size: 11px;");
        skillLayout->addWidget(m_skillNotes[k]);
    }
    left->addWidget(skillBox);

    auto *conclusionBox = new QGroupBox(tr("Conclusion"), page);
    auto *cl = new QVBoxLayout(conclusionBox);
    m_swotSummary = new QTextBrowser(conclusionBox);
    m_swotSummary->setFrameShape(QFrame::NoFrame);
    cl->addWidget(m_swotSummary);
    left->addWidget(conclusionBox, 1);


    auto *grid = new QGridLayout;
    grid->addWidget(makeSwotBox(tr("Strengths"), "#2e9e5b", m_strengths), 0, 0);
    grid->addWidget(makeSwotBox(tr("Weaknesses"), "#d9534f", m_weaknesses), 0, 1);
    grid->addWidget(makeSwotBox(tr("Opportunities"), "#3d7eff", m_opportunities), 1, 0);
    grid->addWidget(makeSwotBox(tr("Threats"), "#e69b00", m_threats), 1, 1);

    body->addLayout(left, 2);
    body->addLayout(grid, 3);
    v->addLayout(body, 1);
    return page;
}

void MainWindow::updateSwot()
{
    struct Sub { QString name; QString sem; double credits; double marks; unsigned mask; };
    QList<Sub> subs;
    QStringList unknown;

    for (int r = 0; r < m_semesterTable->rowCount(); ++r) {
        auto *sem = m_semesterTable->item(r, ColSemester);
        auto *subj = m_semesterTable->item(r, ColSubject);
        auto *cred = m_semesterTable->item(r, ColCredits);
        auto *mark = m_semesterTable->item(r, ColMarks);
        if (!sem || !subj || !cred || !mark)
            continue;
        bool okC = false, okM = false;
        const double credits = cred->text().toDouble(&okC);
        const double marks = mark->text().toDouble(&okM);
        if (!okC || !okM || credits <= 0.0)
            continue;

        bool known = false;
        const unsigned mask = skillMaskFor(subj->text(), &known);
        if (!known)
            unknown << subj->text().trimmed();
        subs.append(Sub{subj->text().trimmed(), sem->text().trimmed(), credits, marks, mask});
    }


    if (subs.isEmpty()) {
        for (int k = 0; k < SkillTotal; ++k) {
            m_skillBars[k]->setValue(0);
            m_skillBars[k]->setFormat(tr("No data"));
            m_skillBars[k]->setStyleSheet(QString());
            m_skillNotes[k]->setText(tr("No subjects mapped to this skill yet."));
        }
        const QString empty = tr("Add or import subjects in Semester Tracking to generate the analysis.");
        fillBrowser(m_strengths, {}, empty);
        fillBrowser(m_weaknesses, {}, empty);
        fillBrowser(m_opportunities, {}, empty);
        fillBrowser(m_threats, {}, empty);
        m_swotSummary->setHtml(QStringLiteral("<p style='color:gray'>") + empty.toHtmlEscaped()
                               + QStringLiteral("</p>"));
        return;
    }


    double sw[SkillTotal] = {};
    double sc[SkillTotal] = {};
    QStringList names[SkillTotal];
    QMap<QString, SemAgg> sems;
    double totalW = 0.0, totalC = 0.0;

    for (const Sub &s : subs) {
        for (int k = 0; k < SkillTotal; ++k) {
            if (s.mask & (1u << k)) {
                sw[k] += s.credits * s.marks;
                sc[k] += s.credits;
                names[k] << QStringLiteral("%1 (%2%)").arg(s.name).arg(qRound(s.marks));
            }
        }
        SemAgg &a = sems[s.sem.isEmpty() ? QStringLiteral("?") : s.sem];
        a.w += s.credits * s.marks;
        a.c += s.credits;
        totalW += s.credits * s.marks;
        totalC += s.credits;
    }

    double score[SkillTotal];
    int best = -1, worst = -1;
    for (int k = 0; k < SkillTotal; ++k) {
        score[k] = sc[k] > 0.0 ? sw[k] / sc[k] : -1.0;
        if (score[k] < 0.0)
            continue;
        if (best < 0 || score[k] > score[best]) best = k;
        if (worst < 0 || score[k] < score[worst]) worst = k;
    }


    for (int k = 0; k < SkillTotal; ++k) {
        QProgressBar *bar = m_skillBars[k];
        if (score[k] < 0.0) {
            bar->setValue(0);
            bar->setFormat(tr("No data"));
            bar->setStyleSheet(QString());
            m_skillNotes[k]->setText(tr("No subjects mapped to this skill."));
        } else {
            bar->setValue(qRound(score[k]));
            bar->setFormat(QString::number(qRound(score[k])) + "%");
            bar->setStyleSheet(
                QStringLiteral("QProgressBar { border: 1px solid #999; border-radius: 3px; "
                               "text-align: center; } "
                               "QProgressBar::chunk { background: %1; }").arg(colorFor(score[k])));
            m_skillNotes[k]->setText(QStringLiteral("%1: %2").arg(levelFor(score[k]),
                                                                  names[k].join(", ")));
        }
    }


    QStringList semKeys = sems.keys();
    QCollator coll;
    coll.setNumericMode(true);
    std::sort(semKeys.begin(), semKeys.end(),
              [&coll](const QString &a, const QString &b) { return coll.compare(a, b) < 0; });

    bool hasTrend = false;
    double delta = 0.0;
    QString prevSem, lastSem;
    if (semKeys.size() >= 2) {
        prevSem = semKeys.at(semKeys.size() - 2);
        lastSem = semKeys.last();
        const SemAgg p = sems.value(prevSem);
        const SemAgg l = sems.value(lastSem);
        delta = l.w / l.c - p.w / p.c;
        hasTrend = true;
    }

    QList<Sub> byMarks = subs;
    std::sort(byMarks.begin(), byMarks.end(),
              [](const Sub &a, const Sub &b) { return a.marks > b.marks; });

    const auto ok = [&](int k, double threshold) { return score[k] >= threshold; };
    const auto pct = [](double v) { return QString::number(qRound(v)); };

    QStringList S, W, O, T;


    for (int k = 0; k < SkillTotal; ++k)
        if (score[k] >= 75.0)
            S << QString::fromLatin1(kStrength[k]) + QStringLiteral(" (%1%)").arg(pct(score[k]));
    int shown = 0;
    for (const Sub &s : byMarks) {
        if (s.marks < 85.0 || shown >= 3)
            break;
        S << tr("Excellent result in %1 (%2%)").arg(s.name).arg(qRound(s.marks));
        ++shown;
    }
    if (hasTrend && delta >= 3.0)
        S << tr("Improving trend: average rose by %1 points from semester %2 to %3")
                 .arg(delta, 0, 'f', 1).arg(prevSem).arg(lastSem);


    for (int k = 0; k < SkillTotal; ++k)
        if (score[k] >= 0.0 && score[k] < 60.0)
            W << QString::fromLatin1(kWeakness[k]) + QStringLiteral(" (%1%)").arg(pct(score[k]));
    shown = 0;
    for (auto it = byMarks.crbegin(); it != byMarks.crend() && shown < 3; ++it) {
        if (it->marks >= 50.0)
            break;
        W << tr("Low marks in %1 (%2%)").arg(it->name).arg(qRound(it->marks));
        ++shown;
    }


    for (int k = 0; k < SkillTotal; ++k)
        if (score[k] >= 60.0 && score[k] < 75.0)
            O << QString::fromLatin1(kOpportunity[k]);
    if (ok(SkLogical, 70.0) && ok(SkAnalytical, 70.0))
        O << tr("Logic and analysis are both strong: a good fit for software development, "
                "data science and AI-related paths.");
    if (ok(SkQuantitative, 70.0) && ok(SkAnalytical, 70.0))
        O << tr("Calculation and analysis are both strong: suits data analysis, finance, "
                "research and engineering design roles.");
    if (ok(SkCommunication, 70.0) && ok(SkConceptual, 70.0))
        O << tr("Concepts and communication are both strong: suits teaching, consulting, "
                "technical writing and management roles.");
    if (ok(SkPractical, 70.0))
        O << tr("Strong hands-on ability: look for internships, lab assistantships and "
                "project-based work.");
    if (best >= 0 && worst >= 0 && score[best] >= 75.0 && score[worst] < 60.0)
        O << tr("Use your strong %1 skills to support the weaker %2 area "
                "(study groups, worked examples).")
                 .arg(skillName(best).toLower(), skillName(worst).toLower());
    if (hasTrend && delta >= 3.0)
        O << tr("The upward trend can be sustained to raise the overall CGPA further.");
    if (O.isEmpty())
        O << tr("Lifting mid-range subjects above 85% opens up honours, scholarships and "
                "better placement options.");


    QStringList failing, heavy;
    for (const Sub &s : byMarks) {
        if (s.marks < 40.0)
            failing << QStringLiteral("%1 (%2%)").arg(s.name).arg(qRound(s.marks));
        else if (s.marks < 50.0 && s.credits >= 4.0)
            heavy << QStringLiteral("%1 (%2%)").arg(s.name).arg(qRound(s.marks));
    }
    if (!failing.isEmpty())
        T << tr("Risk of failing / backlog in: %1. Backlogs can delay graduation and hurt "
                "placement prospects.").arg(failing.join(", "));
    if (!heavy.isEmpty())
        T << tr("High-credit subjects close to the pass line (%1) can pull the CGPA down sharply.")
                 .arg(heavy.join(", "));
    if (hasTrend && delta <= -3.0)
        T << tr("Declining trend: average fell by %1 points from semester %2 to %3.")
                 .arg(-delta, 0, 'f', 1).arg(prevSem).arg(lastSem);
    if (best >= 0 && worst >= 0 && score[best] - score[worst] >= 25.0)
        T << tr("Large gap between the strongest skill (%1) and the weakest (%2) may limit "
                "performance in subjects that need both.")
                 .arg(skillName(best), skillName(worst));
    if (score[SkQuantitative] >= 0.0 && score[SkQuantitative] < 60.0
        && (score[SkLogical] >= 0.0 || score[SkAnalytical] >= 0.0))
        T << tr("Weak calculation skills can hold back advanced analytical and technical "
                "subjects that build on mathematics.");

    fillBrowser(m_strengths, S, tr("No standout strengths yet. Raise marks in key subjects to build them."));
    fillBrowser(m_weaknesses, W, tr("No clear weaknesses found in the current data."));
    fillBrowser(m_opportunities, O, tr("No opportunities identified yet."));
    fillBrowser(m_threats, T, tr("No major threats found in the current data."));


    QString html = tr("<p>Based on <b>%1</b> subject(s) across <b>%2</b> semester(s) "
                      "(overall <b>%3</b>%), the student looks like a <b>%4</b>.</p>")
                       .arg(subs.size()).arg(semKeys.size())
                       .arg(QString::number(totalW / totalC, 'f', 1))
                       .arg(QString::fromLatin1(kType[best]));

    html += tr("<p><b>Strongest skill:</b> %1 (%2%)").arg(skillName(best).toHtmlEscaped(), pct(score[best]));
    if (worst != best)
        html += tr("<br><b>Weakest skill:</b> %1 (%2%)")
                    .arg(skillName(worst).toHtmlEscaped(), pct(score[worst]));
    html += QStringLiteral("</p>");

    if (worst != best && score[worst] < 75.0)
        html += tr("<p><b>Recommended focus:</b> %1.</p>")
                    .arg(QString::fromLatin1(kWeakness[worst]).toHtmlEscaped());
    else
        html += tr("<p><b>Recommended focus:</b> maintain current performance and aim for 85%+ "
                   "across all skills.</p>");

    if (!unknown.isEmpty())
        html += tr("<p style='color:gray'>Subjects not recognised (counted as Conceptual "
                   "Understanding): %1</p>").arg(unknown.join(", ").toHtmlEscaped());
    m_swotSummary->setHtml(html);
}

void MainWindow::addSemesterRow()
{
    const int row = m_semesterTable->rowCount();
    m_semesterTable->blockSignals(true);
    m_semesterTable->insertRow(row);
    m_semesterTable->setItem(row, ColSemester, new QTableWidgetItem("1"));
    m_semesterTable->setItem(row, ColSubject, new QTableWidgetItem(tr("New Subject")));
    m_semesterTable->setItem(row, ColCredits, new QTableWidgetItem("3"));
    m_semesterTable->setItem(row, ColMarks, new QTableWidgetItem("0"));
    m_semesterTable->blockSignals(false);
    m_semesterTable->editItem(m_semesterTable->item(row, ColSubject));
    analyze();
    setDirty(true);
}

void MainWindow::removeSemesterRow()
{
    const int row = m_semesterTable->currentRow();
    if (row >= 0) {
        m_semesterTable->removeRow(row);
        analyze();
        setDirty(true);
    }
}

void MainWindow::importCsv()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Import Student Data"), QString(),
        tr("CSV files (*.csv *.txt);;All files (*)"));
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        QMessageBox::warning(this, tr("Import"),
                             tr("Cannot read %1:\n%2").arg(path, file.errorString()));
        return;
    }

    QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif
    QStringList lines;
    while (!in.atEnd()) {
        QString l = in.readLine();
        if (lines.isEmpty() && l.startsWith(QChar(0xFEFF)))
            l.remove(0, 1);
        lines << l;
    }


    int first = 0;
    while (first < lines.size() && lines.at(first).trimmed().isEmpty())
        ++first;
    if (first >= lines.size()) {
        QMessageBox::warning(this, tr("Import"), tr("The file is empty."));
        return;
    }

    const QChar delim = detectDelimiter(lines.at(first));


    int iSubject = 0, iCredit = 1, iSemester = 2, iMarks = 3;
    int start = first;


    int hSubject = -1, hCredit = -1, hSemester = -1, hMarks = -1;
    const QStringList header = splitCsvLine(lines.at(first), delim);
    for (int i = 0; i < header.size(); ++i) {
        const QString key = normalizeHeader(header.at(i));
        if (key == "subject" || key == "subjectname" || key == "course" || key == "coursename")
            hSubject = i;
        else if (key == "credit" || key == "credits" || key == "creditpoints")
            hCredit = i;
        else if (key == "semester" || key == "sem")
            hSemester = i;
        else if (key == "marks" || key == "mark" || key == "score" || key == "percentage")
            hMarks = i;
    }
    const int recognised = (hSubject >= 0) + (hCredit >= 0) + (hSemester >= 0) + (hMarks >= 0);
    if (recognised == 4) {
        iSubject = hSubject;
        iCredit = hCredit;
        iSemester = hSemester;
        iMarks = hMarks;
        start = first + 1;
    } else if (recognised > 0) {
        QMessageBox::warning(this, tr("Import"),
                             tr("The header row must contain all four columns:\n"
                                "Subject, Credit, Semester, Marks."));
        return;
    }

    struct Row { QString semester, subject, credits, marks; };
    QList<Row> good;
    QStringList skipped;
    const int maxIndex = qMax(qMax(iSubject, iCredit), qMax(iSemester, iMarks));

    for (int ln = start; ln < lines.size(); ++ln) {
        if (lines.at(ln).trimmed().isEmpty())
            continue;
        const QStringList f = splitCsvLine(lines.at(ln), delim);
        const int lineNo = ln + 1;

        if (f.size() <= maxIndex) {
            skipped << tr("Line %1: missing columns").arg(lineNo);
            continue;
        }
        const QString subject = f.at(iSubject);
        const QString semester = f.at(iSemester);
        bool okC = false, okM = false;
        const double credits = f.at(iCredit).toDouble(&okC);
        const double marks = f.at(iMarks).toDouble(&okM);

        if (subject.isEmpty())
            skipped << tr("Line %1: subject name is empty").arg(lineNo);
        else if (semester.isEmpty())
            skipped << tr("Line %1: semester is empty").arg(lineNo);
        else if (!okC || credits <= 0.0)
            skipped << tr("Line %1: credit must be a number above 0").arg(lineNo);
        else if (!okM || marks < 0.0 || marks > 100.0)
            skipped << tr("Line %1: marks must be a number from 0 to 100").arg(lineNo);
        else
            good.append({semester, subject, f.at(iCredit), f.at(iMarks)});
    }

    if (good.isEmpty()) {
        QMessageBox box(QMessageBox::Warning, tr("Import"),
                        tr("No valid rows were found in the file."), QMessageBox::Ok, this);
        box.setDetailedText(skipped.join('\n'));
        box.exec();
        return;
    }


    if (m_semesterTable->rowCount() > 0) {
        QMessageBox ask(this);
        ask.setIcon(QMessageBox::Question);
        ask.setWindowTitle(tr("Import"));
        ask.setText(tr("The table already contains data."));
        ask.setInformativeText(tr("Replace it, or add the %1 imported rows to it?").arg(good.size()));
        QPushButton *replaceBtn = ask.addButton(tr("Replace"), QMessageBox::DestructiveRole);
        QPushButton *appendBtn = ask.addButton(tr("Append"), QMessageBox::AcceptRole);
        ask.addButton(QMessageBox::Cancel);
        ask.exec();
        if (ask.clickedButton() == replaceBtn)
            m_semesterTable->setRowCount(0);
        else if (ask.clickedButton() != appendBtn)
            return;
    }

    m_semesterTable->blockSignals(true);
    for (const Row &r : good) {
        const int row = m_semesterTable->rowCount();
        m_semesterTable->insertRow(row);
        m_semesterTable->setItem(row, ColSemester, new QTableWidgetItem(r.semester));
        m_semesterTable->setItem(row, ColSubject, new QTableWidgetItem(r.subject));
        m_semesterTable->setItem(row, ColCredits, new QTableWidgetItem(r.credits));
        m_semesterTable->setItem(row, ColMarks, new QTableWidgetItem(r.marks));
    }
    m_semesterTable->blockSignals(false);
    analyze();
    setDirty(true);

    statusBar()->showMessage(tr("Imported %1 rows from %2")
                                 .arg(good.size()).arg(QFileInfo(path).fileName()), 5000);
    m_sidebar->setCurrentRow(1);   // jump to Semester Tracking

    if (!skipped.isEmpty()) {
        QMessageBox box(QMessageBox::Information, tr("Import finished"),
                        tr("Imported %1 rows. Skipped %2 rows with problems.")
                            .arg(good.size()).arg(skipped.size()),
                        QMessageBox::Ok, this);
        box.setDetailedText(skipped.join('\n'));
        box.exec();
    }
}

void MainWindow::updateCharts()
{
    QVector<BarChart::Bar> subjectBars;
    QMap<QString, QPair<double, double>> semAgg;

    for (int r = 0; r < m_semesterTable->rowCount(); ++r) {
        auto *sem = m_semesterTable->item(r, ColSemester);
        auto *subj = m_semesterTable->item(r, ColSubject);
        auto *cred = m_semesterTable->item(r, ColCredits);
        auto *mark = m_semesterTable->item(r, ColMarks);
        if (!sem || !subj || !cred || !mark)
            continue;

        bool okC = false, okM = false;
        const double credits = cred->text().toDouble(&okC);
        const double marks = mark->text().toDouble(&okM);
        if (!okC || !okM || credits <= 0.0)
            continue;

        subjectBars.append(BarChart::Bar{subj->text().trimmed(), marks, barColor(marks)});

        const QString key = sem->text().trimmed().isEmpty() ? QStringLiteral("?")
                                                            : sem->text().trimmed();
        semAgg[key].first += credits * marks;
        semAgg[key].second += credits;
    }

    QStringList keys = semAgg.keys();
    QCollator coll;
    coll.setNumericMode(true);
    std::sort(keys.begin(), keys.end(),
              [&coll](const QString &a, const QString &b) { return coll.compare(a, b) < 0; });

    QVector<BarChart::Bar> semesterBars;
    for (const QString &key : keys) {
        const double avg = semAgg.value(key).first / semAgg.value(key).second;
        bool isNumber = false;
        key.toInt(&isNumber);
        semesterBars.append(BarChart::Bar{isNumber ? tr("Sem %1").arg(key) : key, avg, barColor(avg)});
    }

    m_subjectChart->setBars(subjectBars);
    m_semesterChart->setBars(semesterBars);
}

void MainWindow::analyze()
{
    updateSwot();
    updateCharts();

    double totalCredits = 0.0, weighted = 0.0;
    int count = 0;
    double lowest = 101.0;
    QString weakest;

    QStringList urgent, improve, strong;

    for (int r = 0; r < m_semesterTable->rowCount(); ++r) {
        auto *subj = m_semesterTable->item(r, ColSubject);
        auto *cred = m_semesterTable->item(r, ColCredits);
        auto *mark = m_semesterTable->item(r, ColMarks);
        if (!subj || !cred || !mark)
            continue;

        bool okC = false, okM = false;
        const double credits = cred->text().toDouble(&okC);
        const double marks = mark->text().toDouble(&okM);
        if (!okC || !okM || credits <= 0.0)
            continue;

        totalCredits += credits;
        weighted += credits * marks;
        ++count;

        if (marks < lowest) {
            lowest = marks;
            weakest = subj->text();
        }

        if (marks < 50.0)
            urgent << subj->text();
        else if (marks < 70.0)
            improve << subj->text();
        else if (marks >= 85.0)
            strong << subj->text();
    }

    if (count == 0) {
        m_overallLabel->setText("--");
        m_cgpaLabel->setText("--");
        m_subjectsLabel->setText("0");
        m_weakestLabel->setText("--");
        m_suggestions->setHtml(tr("<p>Add subjects and marks in <b>Semester Tracking</b> "
                                  "to get suggestions.</p>"));
        return;
    }

    const double overall = weighted / totalCredits;
    m_overallLabel->setText(QString::number(overall, 'f', 1) + "%");
    m_cgpaLabel->setText(QString::number(overall / 10.0, 'f', 2));
    m_subjectsLabel->setText(QString::number(count));
    m_weakestLabel->setText(weakest);

    QString html;
    if (!urgent.isEmpty())
        html += tr("<h3 style='color:#d9534f'>Needs urgent attention (below 50%)</h3><ul><li>%1</li></ul>"
                   "<p>Book time with the instructor, revisit fundamentals and practise past papers.</p>")
                    .arg(urgent.join("</li><li>"));
    if (!improve.isEmpty())
        html += tr("<h3 style='color:#e69b00'>Can improve (50-70%)</h3><ul><li>%1</li></ul>"
                   "<p>Set a weekly revision slot and focus on topics where marks were lost.</p>")
                    .arg(improve.join("</li><li>"));
    if (!strong.isEmpty())
        html += tr("<h3 style='color:#2e9e5b'>Strong subjects (85%+)</h3><ul><li>%1</li></ul>"
                   "<p>Keep it up, and consider helping peers or taking advanced electives here.</p>")
                    .arg(strong.join("</li><li>"));
    if (html.isEmpty())
        html = tr("<p>Performance is steady. Aim to push your mid-range subjects above 85%.</p>");

    m_suggestions->setHtml(html);
}


void MainWindow::setDirty(bool dirty)
{
    m_dirty = dirty;
    setWindowModified(dirty);
}

void MainWindow::startSession(const UserInfo &user)
{
    m_user = user;
    setWindowTitle(tr("Student Performance Analyzer - %1[*]").arg(user.fullName));
    m_userLabel->setText(tr("Signed in as %1 (%2)").arg(user.fullName, user.username));
    loadFromDatabase();
}


bool MainWindow::collectRecords(QList<RecordRow> &rows)
{
    rows.clear();
    for (int r = 0; r < m_semesterTable->rowCount(); ++r) {
        const auto text = [&](int col) {
            auto *item = m_semesterTable->item(r, col);
            return item ? item->text().trimmed() : QString();
        };

        RecordRow rec;
        rec.semester = text(ColSemester);
        rec.subject = text(ColSubject);
        bool okC = false, okM = false;
        rec.credits = text(ColCredits).toDouble(&okC);
        rec.marks = text(ColMarks).toDouble(&okM);

        QString problem;
        int badCol = ColSubject;
        if (rec.semester.isEmpty()) {
            problem = tr("the semester is empty");
            badCol = ColSemester;
        } else if (rec.subject.isEmpty()) {
            problem = tr("the subject name is empty");
            badCol = ColSubject;
        } else if (!okC || rec.credits <= 0.0) {
            problem = tr("credits must be a number above 0");
            badCol = ColCredits;
        } else if (!okM || rec.marks < 0.0 || rec.marks > 100.0) {
            problem = tr("marks must be a number from 0 to 100");
            badCol = ColMarks;
        }

        if (!problem.isEmpty()) {
            m_sidebar->setCurrentRow(1);
            m_semesterTable->setCurrentCell(r, badCol);
            QMessageBox::warning(this, tr("Cannot save"),
                                 tr("Row %1: %2.\nFix it and save again.").arg(r + 1).arg(problem));
            return false;
        }
        rows.append(rec);
    }
    return true;
}

bool MainWindow::saveToDatabase()
{
    if (m_user.id < 0)
        return false;

    QList<RecordRow> rows;
    if (!collectRecords(rows))
        return false;

    QString error;
    if (!m_db->saveRecords(m_user.id, rows, &error)) {
        QMessageBox::warning(this, tr("Save failed"),
                             tr("Could not save your data:\n%1").arg(error));
        return false;
    }
    setDirty(false);
    statusBar()->showMessage(tr("Saved %1 records").arg(rows.size()), 4000);
    return true;
}

void MainWindow::loadFromDatabase()
{
    if (m_user.id < 0)
        return;

    QList<RecordRow> rows;
    QString error;
    if (!m_db->loadRecords(m_user.id, &rows, &error)) {
        QMessageBox::warning(this, tr("Load failed"),
                             tr("Could not load your data:\n%1").arg(error));
        return;
    }

    m_semesterTable->blockSignals(true);
    m_semesterTable->setRowCount(0);
    for (const RecordRow &r : rows) {
        const int row = m_semesterTable->rowCount();
        m_semesterTable->insertRow(row);
        m_semesterTable->setItem(row, ColSemester, new QTableWidgetItem(r.semester));
        m_semesterTable->setItem(row, ColSubject, new QTableWidgetItem(r.subject));
        m_semesterTable->setItem(row, ColCredits, new QTableWidgetItem(QString::number(r.credits)));
        m_semesterTable->setItem(row, ColMarks, new QTableWidgetItem(QString::number(r.marks)));
    }
    m_semesterTable->blockSignals(false);

    analyze();
    setDirty(false);
    statusBar()->showMessage(tr("Loaded %1 records").arg(rows.size()), 4000);
}

bool MainWindow::maybeSave()
{
    if (!m_dirty || m_user.id < 0)
        return true;

    const auto answer = QMessageBox::warning(
        this, tr("Unsaved changes"),
        tr("You have changes that are not saved to the database.\nSave them now?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    if (answer == QMessageBox::Save)
        return saveToDatabase();
    return answer == QMessageBox::Discard;
}

void MainWindow::saveData()
{
    saveToDatabase();
}

void MainWindow::reloadData()
{
    if (maybeSave())
        loadFromDatabase();
}

void MainWindow::logout()
{
    if (!maybeSave())
        return;


    m_user = UserInfo();
    m_semesterTable->blockSignals(true);
    m_semesterTable->setRowCount(0);
    m_semesterTable->blockSignals(false);
    analyze();
    setDirty(false);
    setWindowTitle(tr("Student Performance Analyzer"));
    m_userLabel->setText(tr("Not signed in"));
    m_sidebar->setCurrentRow(0);

    LoginDialog dialog(m_db, this);
    if (dialog.exec() == QDialog::Accepted)
        startSession(dialog.user());
    else
        close();
}

void MainWindow::about()
{
    QMessageBox::about(this, tr("About"),
                       tr("<b>Student Performance Analyzer</b><br>Built with Qt %1"
                          "<br><br>Data file:<br>%2")
                           .arg(QString::fromLatin1(QT_VERSION_STR), m_db->path().toHtmlEscaped()));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!maybeSave()) {
        event->ignore();
        return;
    }
    writeSettings();
    event->accept();
}

void MainWindow::readSettings()
{
    QSettings s("StudentAnalyzer", "StudentPerformanceAnalyzer");
    restoreGeometry(s.value("geometry").toByteArray());
    restoreState(s.value("windowState").toByteArray());
}

void MainWindow::writeSettings()
{
    QSettings s("StudentAnalyzer", "StudentPerformanceAnalyzer");
    s.setValue("geometry", saveGeometry());
    s.setValue("windowState", saveState());
}