// Author: Imanol Munoz-Pandiella 2023 based on Marc Comino 2020

#ifndef GLWIDGET_H_
#define GLWIDGET_H_

#include <QElapsedTimer>
#include <QTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLWidget>
#include <QString>

#include <array>
#include <memory>
#include <vector>

#include "./camera.h"
#include "./triangle_mesh.h"

class GLWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
  Q_OBJECT

 public:
  static const int kReliefFaceCount = 6;
  static const int kReliefMapSize = 1024;
  const glm::vec3 kLightWorld = glm::vec3(0.0f, 0.0f, 10.0f);

  explicit GLWidget(QWidget *parent = nullptr);
  ~GLWidget();

  void SetDepthScale(double v);
  void SetSupportSize(double v);
  void SetLinearSteps(int v) { linear_steps_ = v; update(); }
  void SetBinarySteps(int v) { binary_steps_ = v; update(); }
  void SetSearchMode(int idx) { search_mode_ = idx; update(); }
  void SetShowOriginal(bool checked) { show_original_ = checked; update(); }
  void SetShowError(bool checked) { show_error_ = checked; update(); }

  bool LoadModel(const QString &filename);
  bool GenerateReliefMaps();
  bool ExportReliefMaps(const QString &directory);

 protected:
  void initializeGL() override;
  void resizeGL(int w, int h) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;

 protected slots:
  void paintGL() override;

 signals:
  void SetFaces(QString);
  void SetVertices(QString);
  void SetFramerate(QString);

 private:
  QTimer *timer_;
  bool LoadMeshProgram();
  bool LoadMapGenProgram();
  void UploadMesh();
  void UpdateFramerate();
  void UploadCube();

  data_visualization::Camera camera_;
  std::unique_ptr<data_representation::TriangleMesh> mesh_;
  std::unique_ptr<QOpenGLShaderProgram> mesh_program_;
  std::unique_ptr<QOpenGLShaderProgram> relief_program_;
  std::unique_ptr<QOpenGLShaderProgram> map_gen_program_;

  bool initialized_;
  float width_;
  float height_;

  GLuint VAO_;
  GLuint VBO_vertices_;
  GLuint VBO_normals_;
  GLuint VBO_texcoords_;
  GLuint VBO_indices_;

  GLuint cube_VAO_ = 0;
  GLuint cube_VBO_vertices_ = 0;
  GLuint cube_VBO_indices_ = 0;

  GLuint relief_height_texture_;
  GLuint relief_normal_texture_;
  GLuint relief_color_texture_;
  bool relief_maps_ready_;

  QElapsedTimer fps_timer_;
  int frame_count_;

  double depth_scale_ = 1.0;
  double support_size_ = 0.05;
  int linear_steps_ = 48;
  int binary_steps_ = 8;
  int search_mode_ = 0; // 0: Linear, 1: Linear + Binary
  bool show_original_ = false;
  bool show_error_ = false;
};

#endif  // GLWIDGET_H_
