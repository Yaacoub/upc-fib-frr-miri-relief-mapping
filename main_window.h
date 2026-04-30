// Author: Imanol Munoz-Pandiella 2023 based on Marc Comino 2020

#ifndef MAIN_WINDOW_H_
#define MAIN_WINDOW_H_

#include <QMainWindow>

namespace Ui {
class MainWindow;
}

namespace gui {

class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow();

  void show();

 private slots:
  void on_actionQuit_triggered();
  void on_actionLoad_triggered();
  void on_depthScaleSpin_valueChanged(double v);
  void on_supportSizeSpin_valueChanged(double v);
  void on_linearStepsSpin_valueChanged(int v);
  void on_binaryStepsSpin_valueChanged(int v);
  void on_searchModeCombo_currentIndexChanged(int idx);
  void on_cbShowOriginal_toggled(bool checked);
  void on_cbShowError_toggled(bool checked);
  void on_btnExportMaps_clicked();

 private:
  Ui::MainWindow *ui;
};

}  // namespace gui

#endif  // MAIN_WINDOW_H_
