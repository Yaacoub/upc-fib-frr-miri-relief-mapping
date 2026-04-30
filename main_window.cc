// Author: Imanol Munoz-Pandiella 2023 based on Marc Comino 2020

#include <main_window.h>

#include <QFileDialog>
#include <QMessageBox>
#include <QDebug>

#include "./ui_main_window.h"

namespace gui {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  ui->glwidget->SetDepthScale(ui->depthScaleSpin->value());
  ui->glwidget->SetSupportSize(ui->supportSizeSpin->value());
  ui->glwidget->SetLinearSteps(ui->linearStepsSpin->value());
  ui->glwidget->SetBinarySteps(ui->binaryStepsSpin->value());
  ui->glwidget->SetSearchMode(ui->searchModeCombo->currentIndex());
  ui->glwidget->SetShowOriginal(ui->cbShowOriginal->isChecked());
  ui->glwidget->SetShowError(ui->cbShowError->isChecked());
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::show() { QMainWindow::show(); }

void MainWindow::on_actionQuit_triggered() { close(); }

void MainWindow::on_actionLoad_triggered() {
  const QString filename = QFileDialog::getOpenFileName(
      this, tr("Load model"), "./", tr("3D Files (*.ply *.obj)"));

  if (!filename.isNull() && !ui->glwidget->LoadModel(filename)) {
    QMessageBox::warning(this, tr("Error"), tr("The file could not be opened"));
  }
}

void MainWindow::on_depthScaleSpin_valueChanged(double v) {
  ui->glwidget->SetDepthScale(v);
}

void MainWindow::on_supportSizeSpin_valueChanged(double v) {
  ui->glwidget->SetSupportSize(v);
}

void MainWindow::on_linearStepsSpin_valueChanged(int v) {
  ui->glwidget->SetLinearSteps(v);
}

void MainWindow::on_binaryStepsSpin_valueChanged(int v) {
  ui->glwidget->SetBinarySteps(v);
}

void MainWindow::on_searchModeCombo_currentIndexChanged(int idx) {
  ui->glwidget->SetSearchMode(idx);
}

void MainWindow::on_cbShowOriginal_toggled(bool checked) {
  ui->glwidget->SetShowOriginal(checked);
}

void MainWindow::on_cbShowError_toggled(bool checked) {
  ui->glwidget->SetShowError(checked);
}

void MainWindow::on_btnExportMaps_clicked() {
  QString dir = QFileDialog::getExistingDirectory(this, tr("Select Directory to Export Maps"), "./");
  if (!dir.isEmpty()) {
    if (ui->glwidget->ExportReliefMaps(dir)) {
      QMessageBox::information(this, tr("Success"), tr("All 6 relief maps exported successfully!"));
    } else {
      QMessageBox::warning(this, tr("Error"), tr("Could not export maps. Make sure a model is loaded."));
    }
  }
}

}  // namespace gui
