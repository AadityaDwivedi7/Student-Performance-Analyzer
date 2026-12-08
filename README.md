# Student-Performance-Analyzer
Desktop app in C++17 and Qt Widgets for analyzing student performance. Includes secure student login (salted PBKDF2) with SQLite storage, a dashboard with bar graphs, CGPA and weighted percentage, semester tracking with CSV import, improvement suggestions, and a skill-based SWOT analysis. Builds with Qt 5.15 or Qt 6 (Widgets and SQL).

Features

Secure student login and sign-up (salted PBKDF2 password hashing), with each student's data saved in a local SQLite database through QtSql
Performance dashboard showing overall percentage, approximate CGPA, the weakest subject, and bar graphs of marks per subject and average per semester
Semester tracking with an editable table and CSV import (subject, credits, semester, marks)
Improvement suggestions based on each subject's mark band
SWOT analysis that maps subjects to six skills (analytical, calculative, logical, conceptual, communication, practical), then gives skill scores, strengths, weaknesses, opportunities, threats and a learner-type summary

Build: Qt 5.15 or Qt 6 with the Widgets and SQL modules. In the project file, use QT += widgets sql for qmake, or Qt::Sql for CMake.

Topics: cpp qt qt6 sqlite desktop-app student-performance data-analysis

I haven't compiled the code in a Qt toolchain, so build it once in Qt Creator before publishing and add a license file if you want one.
