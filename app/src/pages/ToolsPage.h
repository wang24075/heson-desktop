#pragma once

/**
 * 工具页：简易计算器、进制转换、日期计算、BMI、单位换算。
 * 全部为本地计算，结构与网页 /tools 一致。
 */

#include <QString>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QDateEdit;
class QButtonGroup;

class ToolsPage : public QWidget
{
    Q_OBJECT
public:
    explicit ToolsPage(QWidget *parent = nullptr);

private:
    void buildUi();
    QWidget *buildCalculator(QWidget *parent);
    QWidget *buildBaseConverter(QWidget *parent);
    QWidget *buildDateCalculator(QWidget *parent);
    QWidget *buildBmi(QWidget *parent);
    QWidget *buildUnits(QWidget *parent);

    QLineEdit *m_calcDisplay = nullptr;
    QLabel *m_calcMessage = nullptr;
    bool m_calcDone = false;

    QComboBox *m_baseFrom = nullptr;
    QComboBox *m_baseTo = nullptr;
    QLineEdit *m_baseValue = nullptr;
    QLabel *m_baseResult = nullptr;
    QLabel *m_baseError = nullptr;

    QDateEdit *m_dateStart = nullptr;
    QDateEdit *m_dateEnd = nullptr;
    QDateEdit *m_dateBase = nullptr;
    QSpinBox *m_dateOffset = nullptr;
    QLabel *m_dateDiff = nullptr;
    QLabel *m_dateAdd = nullptr;

    QLineEdit *m_bmiWeight = nullptr;
    QLineEdit *m_bmiHeight = nullptr;
    QLabel *m_bmiResult = nullptr;
    QLabel *m_bmiError = nullptr;

    QButtonGroup *m_unitCategory = nullptr;
    QLineEdit *m_unitValue = nullptr;
    QComboBox *m_unitFrom = nullptr;
    QComboBox *m_unitTo = nullptr;
    QLabel *m_unitResult = nullptr;
    QLabel *m_unitError = nullptr;
    QString m_unitCategoryKey = QStringLiteral("length");
};
