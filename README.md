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

#WORKING SCREENSHOTS -> 



<img width="200" height="200" alt="Screenshot 2026-11-15 145656" src="https://github.com/user-attachments/assets/d49f2fce-7326-431c-a496-0e52fa514b0d" />

<img width="200" height="200" alt="Screenshot 2026-11-15 150652" src="https://github.com/user-attachments/assets/eb2ee0e7-d1fe-48bc-a98d-5ab3827c6494" />

<img width="200" height="200" alt="Screenshot 2026-11-15 150518" src="https://github.com/user-attachments/assets/a686590f-e644-4a2e-821c-e47e074b38d5" />

<img width="200" height="200" alt="Screenshot 2026-11-15 150810" src="https://github.com/user-attachments/assets/fa7abdd0-d43c-4790-ad0e-d3a0c70e1de8" />






