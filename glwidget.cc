// Author: Imanol Munoz-Pandiella 2023 based on Marc Comino 2020

#include <glwidget.h>

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

#include "./mesh_io.h"

namespace {

const double kFieldOfView = 60.0;
const double kZNear = 0.0001;
const double kZFar = 20.0;

const char *kMeshVertexShader = "../shaders/mesh.vert";
const char *kMeshFragmentShader = "../shaders/mesh.frag";
const char *kMapGenVertexShader = "../shaders/map_gen.vert";
const char *kMapGenFragmentShader = "../shaders/map_gen.frag";

const int kVertexAttributeIdx = 0;
const int kNormalAttributeIdx = 1;
const int kTexCoordAttributeIdx = 2;

bool ReadFile(const std::string &filename, std::string *shader_source) {
  std::ifstream infile(filename.c_str());
  if (!infile.is_open() || !infile.good()) {
    std::cerr << "Error " << filename << " not found." << std::endl;
    return false;
  }

  std::stringstream stream;
  stream << infile.rdbuf();
  *shader_source = stream.str();
  return true;
}

}  // namespace

GLWidget::GLWidget(QWidget *parent)
    : QOpenGLWidget(parent),
      initialized_(false),
      width_(0.0f),
      height_(0.0f),
      VAO_(0),
      VBO_vertices_(0),
      VBO_normals_(0),
      VBO_texcoords_(0),
      VBO_indices_(0),
      relief_height_texture_(0),
      relief_normal_texture_(0),
      relief_color_texture_(0),
      relief_maps_ready_(false),
      frame_count_(0) {
  setFocusPolicy(Qt::StrongFocus);
}

GLWidget::~GLWidget() {
  if (!initialized_) return;

  glDeleteBuffers(1, &VBO_indices_);
  glDeleteBuffers(1, &VBO_texcoords_);
  glDeleteBuffers(1, &VBO_normals_);
  glDeleteBuffers(1, &VBO_vertices_);
  glDeleteVertexArrays(1, &VAO_);

  if (cube_VAO_) glDeleteVertexArrays(1, &cube_VAO_);
  if (cube_VBO_vertices_) glDeleteBuffers(1, &cube_VBO_vertices_);
  if (cube_VBO_indices_) glDeleteBuffers(1, &cube_VBO_indices_);
  
  if (relief_height_texture_) glDeleteTextures(1, &relief_height_texture_);
  if (relief_normal_texture_) glDeleteTextures(1, &relief_normal_texture_);
  if (relief_color_texture_) glDeleteTextures(1, &relief_color_texture_);
}

void GLWidget::SetDepthScale(double v) {
  depth_scale_ = v;
  if (initialized_ && mesh_) {
    makeCurrent();
    GenerateReliefMaps();
  }
  update();
}

void GLWidget::SetSupportSize(double v) {
  support_size_ = v;
  if (initialized_ && mesh_) {
    makeCurrent();
    UploadCube();
    GenerateReliefMaps();
  }
  update();
}

bool GLWidget::LoadModel(const QString &filename) {
  std::string file = filename.toUtf8().constData();
  const size_t pos = file.find_last_of('.');
  const std::string type = pos == std::string::npos ? "" : file.substr(pos + 1);

  std::unique_ptr<data_representation::TriangleMesh> mesh =
      std::make_unique<data_representation::TriangleMesh>();

  bool loaded = false;
  if (type == "ply") {
    loaded = data_representation::ReadFromPly(file, mesh.get());
  } else if (type == "obj") {
    loaded = data_representation::ReadFromObj(file, mesh.get());
  } else if (type == "null") {
    loaded = data_representation::CreateSphere(mesh.get());
  }

  if (!loaded) return false;

  mesh_.reset(mesh.release());
  camera_.UpdateModel(mesh_->min_, mesh_->max_);

  if (initialized_) {
    makeCurrent();
    UploadMesh();
    UploadCube();
    GenerateReliefMaps();
  }

  emit SetFaces(QString::number(static_cast<int>(mesh_->faces_.size() / 3)));
  emit SetVertices(QString::number(static_cast<int>(mesh_->vertices_.size() / 3)));
  update();
  return true;
}

void GLWidget::initializeGL() {
  initializeOpenGLFunctions();

  glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
  glDisable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);

  if (!LoadMeshProgram()) std::cerr << "Error loading mesh program." << std::endl;
  if (!LoadMapGenProgram()) std::cerr << "Error loading map generation program." << std::endl;

  // Generate container textures for the 6-sided relief maps
  glGenTextures(1, &relief_height_texture_);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_height_texture_);
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R32F, kReliefMapSize, kReliefMapSize, kReliefFaceCount, 0, GL_RED, GL_FLOAT, nullptr);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  glGenTextures(1, &relief_normal_texture_);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_normal_texture_);
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, kReliefMapSize, kReliefMapSize, kReliefFaceCount, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  glGenTextures(1, &relief_color_texture_);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_color_texture_);
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, kReliefMapSize, kReliefMapSize, kReliefFaceCount, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  initialized_ = true;
  LoadModel(".null");
  fps_timer_.start();

  timer_ = new QTimer(this);
  connect(timer_, &QTimer::timeout, this, QOverload<>::of(&GLWidget::update));
  timer_->start(16);
}

void GLWidget::resizeGL(int w, int h) {
  if (h == 0) h = 1;
  width_ = static_cast<float>(w);
  height_ = static_cast<float>(h);

  const qreal dpr = devicePixelRatio();
  camera_.SetViewport(0, 0, static_cast<int>(w * dpr), static_cast<int>(h * dpr));
  camera_.SetProjection(kFieldOfView, kZNear, kZFar);
}

void GLWidget::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    camera_.StartRotating(event->position().x(), event->position().y());
  } else if (event->button() == Qt::RightButton) {
    camera_.StartZooming(event->position().x(), event->position().y());
  } else if (event->button() == Qt::MiddleButton) {
    camera_.StartPanning(event->position().x(), event->position().y());
  }
  update();
}

void GLWidget::mouseMoveEvent(QMouseEvent *event) {
  camera_.SetRotationX(event->position().y());
  camera_.SetRotationY(event->position().x());
  camera_.SafeZoom(event->position().y());
  camera_.SafePan(event->position().x(), event->position().y());
  update();
}

void GLWidget::mouseReleaseEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    camera_.StopRotating(event->position().x(), event->position().y());
  } else if (event->button() == Qt::RightButton) {
    camera_.StopZooming(event->position().x(), event->position().y());
  } else if (event->button() == Qt::MiddleButton) {
    camera_.StopPanning(event->position().x(), event->position().y());
  }
  update();
}

void GLWidget::keyPressEvent(QKeyEvent *event) {
  const bool shift = (event->modifiers() & Qt::ShiftModifier);
  if (shift) {
    if (event->key() == Qt::Key_Up) camera_.Pan(0, 1);
    if (event->key() == Qt::Key_Down) camera_.Pan(0, -1);
    if (event->key() == Qt::Key_Left) camera_.Pan(-1, 0);
    if (event->key() == Qt::Key_Right) camera_.Pan(1, 0);
  } else {
    if (event->key() == Qt::Key_Up || event->key() == Qt::Key_W) camera_.Zoom(-1);
    if (event->key() == Qt::Key_Down || event->key() == Qt::Key_S) camera_.Zoom(1);
    if (event->key() == Qt::Key_Left || event->key() == Qt::Key_A) camera_.Rotate(-1);
    if (event->key() == Qt::Key_Right || event->key() == Qt::Key_D) camera_.Rotate(1);
  }

  if (event->key() == Qt::Key_R) {
    LoadMeshProgram();
    LoadMapGenProgram();
  }

  update();
}

void GLWidget::paintGL() {
  glClearColor(1.0f, 1.0f, 1.0f, 1.0f); // Set clear color to white
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  if (!initialized_ || mesh_ == nullptr || mesh_program_ == nullptr) return;

  camera_.SetViewport();
  const glm::mat4x4 projection = camera_.SetProjection();
  const glm::mat4x4 view = camera_.SetView();
  const glm::mat4x4 model = camera_.SetModel();
  const glm::mat4x4 view_model = view * model;
  const glm::mat3x3 normal_matrix =
      glm::transpose(glm::inverse(glm::mat3x3(view_model)));

  mesh_program_->bind();
  glUniformMatrix4fv(mesh_program_->uniformLocation("projection"), 1, GL_FALSE,
                     &projection[0][0]);
  glUniformMatrix4fv(mesh_program_->uniformLocation("view"), 1, GL_FALSE,
                     &view[0][0]);
  glUniformMatrix4fv(mesh_program_->uniformLocation("model"), 1, GL_FALSE,
                     &model[0][0]);
  glUniformMatrix3fv(mesh_program_->uniformLocation("normal_matrix"), 1, GL_FALSE,
                     &normal_matrix[0][0]);
  glUniform3f(mesh_program_->uniformLocation("light_view_space"), 0.0f, 3.0f, 3.0f);
  glUniform3fv(mesh_program_->uniformLocation("light_world"), 1, &kLightWorld[0]);

  mesh_program_->bind();

  // Pass the cube dimensions to the shader
  glm::vec3 center = (mesh_->min_ + mesh_->max_) * 0.5f;
  glm::vec3 extent = (mesh_->max_ - mesh_->min_) * 0.5f;
  float max_radius = std::max({extent.x, extent.y, extent.z});
  float half_cube_size = max_radius * (1.0f + static_cast<float>(support_size_));

  glUniform3fv(mesh_program_->uniformLocation("box_center"), 1, &center[0]);
  glUniform1f(mesh_program_->uniformLocation("box_half_size"), half_cube_size);

  // Bind the 2D texture arrays to texture units 0, 1, and 2
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_color_texture_);
  glUniform1i(mesh_program_->uniformLocation("relief_color_array"), 0);

  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_normal_texture_);
  glUniform1i(mesh_program_->uniformLocation("relief_normal_array"), 1);

  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_height_texture_);
  glUniform1i(mesh_program_->uniformLocation("relief_height_array"), 2);

  // Pass the UI selection for search mode and error visualization as well
  glUniform1i(mesh_program_->uniformLocation("linear_steps"), linear_steps_);
  glUniform1i(mesh_program_->uniformLocation("binary_steps"), binary_steps_);
  glUniform1i(mesh_program_->uniformLocation("search_mode"), search_mode_);
  glUniform1i(mesh_program_->uniformLocation("show_error"), show_error_);
  glUniform1i(mesh_program_->uniformLocation("show_original"), show_original_);

  // Compute camera position in object/local space on the CPU
  glm::vec4 cam_world = glm::inverse(view) * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
  glm::vec4 cam_obj   = glm::inverse(model) * cam_world;
  glm::vec3 cam_pos_obj = glm::vec3(cam_obj);

  glUniform3fv(mesh_program_->uniformLocation("cam_pos_obj"), 1, &cam_pos_obj[0]);

  // Conditionally draw either the original mesh or the proxy cube
  if (show_original_) {
    glBindVertexArray(VAO_);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh_->faces_.size()), GL_UNSIGNED_INT, nullptr);
  } else {
    glBindVertexArray(cube_VAO_);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
  }

  glBindVertexArray(0);

  mesh_program_->release();
  UpdateFramerate();
}

bool GLWidget::LoadMeshProgram() {
  std::string vertex_shader;
  std::string fragment_shader;
  if (!ReadFile(kMeshVertexShader, &vertex_shader) ||
      !ReadFile(kMeshFragmentShader, &fragment_shader)) {
    return false;
  }

  auto program = std::make_unique<QOpenGLShaderProgram>();
  program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertex_shader.c_str());
  program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment_shader.c_str());
  program->bindAttributeLocation("vertex", kVertexAttributeIdx);
  program->bindAttributeLocation("normal", kNormalAttributeIdx);
  program->bindAttributeLocation("texCoord", kTexCoordAttributeIdx);

  if (!program->link()) {
    std::cerr << program->log().toStdString() << std::endl;
    return false;
  }

  mesh_program_ = std::move(program);
  return true;
}

bool GLWidget::LoadMapGenProgram() {
  // Load the vertex and fragment shader source code from files
  std::string vertex_shader;
  std::string fragment_shader;
  
  if (!ReadFile(kMapGenVertexShader, &vertex_shader) ||
      !ReadFile(kMapGenFragmentShader, &fragment_shader)) {
    return false;
  }

  auto program = std::make_unique<QOpenGLShaderProgram>();
  if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertex_shader.c_str())) return false;
  if (!program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment_shader.c_str())) return false;
  
  program->bindAttributeLocation("vertex", kVertexAttributeIdx);
  program->bindAttributeLocation("normal", kNormalAttributeIdx);
  program->bindAttributeLocation("texCoord", kTexCoordAttributeIdx);

  if (!program->link()) {
    std::cerr << program->log().toStdString() << std::endl;
    return false;
  }

  map_gen_program_ = std::move(program);
  return true;
}

void GLWidget::UploadMesh() {
  if (VAO_ == 0) glGenVertexArrays(1, &VAO_);
  if (VBO_vertices_ == 0) glGenBuffers(1, &VBO_vertices_);
  if (VBO_normals_ == 0) glGenBuffers(1, &VBO_normals_);
  if (VBO_texcoords_ == 0) glGenBuffers(1, &VBO_texcoords_);
  if (VBO_indices_ == 0) glGenBuffers(1, &VBO_indices_);

  glBindVertexArray(VAO_);

  glBindBuffer(GL_ARRAY_BUFFER, VBO_vertices_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(float) * mesh_->vertices_.size(),
               mesh_->vertices_.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(kVertexAttributeIdx, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glEnableVertexAttribArray(kVertexAttributeIdx);

  glBindBuffer(GL_ARRAY_BUFFER, VBO_normals_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(float) * mesh_->normals_.size(),
               mesh_->normals_.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(kNormalAttributeIdx, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glEnableVertexAttribArray(kNormalAttributeIdx);

  glBindBuffer(GL_ARRAY_BUFFER, VBO_texcoords_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(float) * mesh_->texCoords_.size(),
               mesh_->texCoords_.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(kTexCoordAttributeIdx, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  glEnableVertexAttribArray(kTexCoordAttributeIdx);

  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, VBO_indices_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(int) * mesh_->faces_.size(),
               mesh_->faces_.data(), GL_STATIC_DRAW);

  glBindVertexArray(0);
}

void GLWidget::UpdateFramerate() {
  ++frame_count_;
  const qint64 elapsed_ms = fps_timer_.elapsed();
  if (elapsed_ms < 500) return;

  const double fps = 1000.0 * static_cast<double>(frame_count_) /
                     static_cast<double>(elapsed_ms);
  emit SetFramerate(QString::number(fps, 'f', 1));
  frame_count_ = 0;
  fps_timer_.restart();
}

bool GLWidget::GenerateReliefMaps() {
  if (!mesh_ || !initialized_ || !map_gen_program_) return false;

  std::cout << "Generating 6-sided Relief Maps on the GPU..." << std::endl;

  // Compute the center and maximum extent of the mesh to define the orthographic projection for the cube faces
  glm::vec3 center = (mesh_->min_ + mesh_->max_) * 0.5f;
  glm::vec3 extent = (mesh_->max_ - mesh_->min_) * 0.5f;
  float max_radius = std::max({extent.x, extent.y, extent.z});

  float half_cube_size = max_radius * (1.0f + static_cast<float>(support_size_));

  glm::mat4x4 ortho_proj = glm::ortho(-half_cube_size, half_cube_size, -half_cube_size, half_cube_size, 0.0f, half_cube_size * 2.0f);

  // Define the view matrices for each of the 6 cube faces (looking towards the center of the mesh)
  // +X, -X, +Y, -Y, +Z, -Z
  std::array<glm::mat4x4, 6> face_views;
  face_views[0] = glm::lookAt(center + glm::vec3(half_cube_size, 0, 0), center, glm::vec3(0, 1, 0));
  face_views[1] = glm::lookAt(center + glm::vec3(-half_cube_size, 0, 0), center, glm::vec3(0, 1, 0));
  face_views[2] = glm::lookAt(center + glm::vec3(0, half_cube_size, 0), center, glm::vec3(0, 0, -1));
  face_views[3] = glm::lookAt(center + glm::vec3(0, -half_cube_size, 0), center, glm::vec3(0, 0, 1));
  face_views[4] = glm::lookAt(center + glm::vec3(0, 0, half_cube_size), center, glm::vec3(0, 1, 0));
  face_views[5] = glm::lookAt(center + glm::vec3(0, 0, -half_cube_size), center, glm::vec3(0, 1, 0));

  // Set up an FBO for rendering to the relief map textures
  GLuint fbo;
  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);

  // Create a renderbuffer for depth testing
  GLuint rbo;
  glGenRenderbuffers(1, &rbo);
  glBindRenderbuffer(GL_RENDERBUFFER, rbo);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kReliefMapSize, kReliefMapSize);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo);

  // Set the viewport to match the relief map size
  glViewport(0, 0, kReliefMapSize, kReliefMapSize);

  // Bind the map generation shader and set the projection matrix uniform
  map_gen_program_->bind();
  glUniformMatrix4fv(map_gen_program_->uniformLocation("projection"), 1, GL_FALSE, &ortho_proj[0][0]);
  glUniform1f(map_gen_program_->uniformLocation("depth_scale"), depth_scale_);

  // Pass the cube dimensions to the shader for correct depth remapping
  float near_plane = 0.0f;
  float far_plane  = half_cube_size * 2.0f;
  glUniform1f(map_gen_program_->uniformLocation("near_plane"), near_plane);
  glUniform1f(map_gen_program_->uniformLocation("far_plane"),  far_plane);

  // The model matrix is identity since the view matrices already position the mesh correctly for each face
  glm::mat4x4 model_mat = glm::mat4x4(1.0f);
  glUniformMatrix4fv(map_gen_program_->uniformLocation("model"), 1, GL_FALSE, &model_mat[0][0]);
  
  // Configure depth testing to ensure correct visibility of fragments when rendering the relief maps
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LESS);
  glDisable(GL_CULL_FACE);

  for (int face = 0; face < kReliefFaceCount; ++face) {
    // Attach the appropriate layer of the texture array to the FBO for rendering
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, relief_height_texture_, 0, face);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, relief_normal_texture_, 0, face);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, relief_color_texture_, 0, face);

    GLenum drawBuffers[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
    glDrawBuffers(3, drawBuffers);

    // Clear the framebuffer for the current face
    const GLfloat clear_height[] = {1.0f, 1.0f, 1.0f, 1.0f}; // Background depth is 1.0
    const GLfloat clear_normal[] = {0.5f, 0.5f, 1.0f, 1.0f}; // Flat background normal
    const GLfloat clear_color[]  = {0.0f, 0.0f, 0.0f, 0.0f}; // Transparent black

    glClearBufferfv(GL_COLOR, 0, clear_height);
    glClearBufferfv(GL_COLOR, 1, clear_normal);
    glClearBufferfv(GL_COLOR, 2, clear_color);
    glClear(GL_DEPTH_BUFFER_BIT);

    // Update the view matrix for the current face
    glUniformMatrix4fv(map_gen_program_->uniformLocation("view"), 1, GL_FALSE, &face_views[face][0][0]);

    // Calculate and upload the correct face-local normal matrix
    glm::mat3x3 normal_mat = glm::transpose(glm::inverse(glm::mat3x3(face_views[face] * model_mat)));
    glUniformMatrix3fv(map_gen_program_->uniformLocation("normal_matrix"), 1, GL_FALSE, &normal_mat[0][0]);

    // Render the mesh to generate the relief map for the current face
    glBindVertexArray(VAO_);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh_->faces_.size()), GL_UNSIGNED_INT, nullptr);
  }

  // Unbind the FBO and clean up
  glBindVertexArray(0);
  map_gen_program_->release();
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDeleteRenderbuffers(1, &rbo);
  glDeleteFramebuffers(1, &fbo);
  
  // Restore the viewport to the widget size
  const qreal dpr = devicePixelRatio();
  glViewport(0, 0, static_cast<GLsizei>(width_ * dpr), static_cast<GLsizei>(height_ * dpr));

  relief_maps_ready_ = true;
  update();
  return true;
}

bool GLWidget::ExportReliefMaps(const QString &directory) {
  if (!relief_maps_ready_) return false;

  makeCurrent();

  // Export colors
  std::vector<unsigned char> color_pixels(kReliefMapSize * kReliefMapSize * 3 * kReliefFaceCount);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_color_texture_);
  glGetTexImage(GL_TEXTURE_2D_ARRAY, 0, GL_RGB, GL_UNSIGNED_BYTE, color_pixels.data());

  // Export normals
  std::vector<unsigned char> normal_pixels(kReliefMapSize * kReliefMapSize * 3 * kReliefFaceCount);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_normal_texture_);
  glGetTexImage(GL_TEXTURE_2D_ARRAY, 0, GL_RGB, GL_UNSIGNED_BYTE, normal_pixels.data());

  // Export heights
  std::vector<float> height_floats(kReliefMapSize * kReliefMapSize * kReliefFaceCount);
  glBindTexture(GL_TEXTURE_2D_ARRAY, relief_height_texture_);
  glGetTexImage(GL_TEXTURE_2D_ARRAY, 0, GL_RED, GL_FLOAT, height_floats.data());

  glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

  // Process and save each of the 6 faces
  for (int face = 0; face < kReliefFaceCount; ++face) {
    size_t face_offset_rgb = face * kReliefMapSize * kReliefMapSize * 3;
    size_t face_offset_float = face * kReliefMapSize * kReliefMapSize;

    // Save color
    QImage color_img(&color_pixels[face_offset_rgb], kReliefMapSize, kReliefMapSize, kReliefMapSize * 3, QImage::Format_RGB888);
    color_img.flipped(Qt::Vertical).save(QString("%1/face_%2_color.png").arg(directory).arg(face));

    // Save normal
    QImage normal_img(&normal_pixels[face_offset_rgb], kReliefMapSize, kReliefMapSize, kReliefMapSize * 3, QImage::Format_RGB888);
    normal_img.flipped(Qt::Vertical).save(QString("%1/face_%2_normal.png").arg(directory).arg(face));

    // Save height (convert float depth map to 0-255 grayscale)
    std::vector<unsigned char> grayscale_heights(kReliefMapSize * kReliefMapSize);
    for (int i = 0; i < kReliefMapSize * kReliefMapSize; ++i) {
      float h = height_floats[face_offset_float + i];
      grayscale_heights[i] = static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, h)) * 255.0f);
    }
    QImage height_img(grayscale_heights.data(), kReliefMapSize, kReliefMapSize, kReliefMapSize, QImage::Format_Grayscale8);
    height_img.flipped(Qt::Vertical).save(QString("%1/face_%2_height.png").arg(directory).arg(face));
  }

  return true;
}

void GLWidget::UploadCube() {
  if (!mesh_) return;

  // Calculate the exact same bounding box used for map generation
  glm::vec3 center = (mesh_->min_ + mesh_->max_) * 0.5f;
  glm::vec3 extent = (mesh_->max_ - mesh_->min_) * 0.5f;
  float max_radius = std::max({extent.x, extent.y, extent.z});
  float half_cube_size = max_radius * (1.0f + static_cast<float>(support_size_));

  // Define the 8 corners of the box
  std::vector<glm::vec3> vertices = {
      center + glm::vec3(-half_cube_size, -half_cube_size,  half_cube_size), // 0: Front-Bottom-Left
      center + glm::vec3( half_cube_size, -half_cube_size,  half_cube_size), // 1: Front-Bottom-Right
      center + glm::vec3( half_cube_size,  half_cube_size,  half_cube_size), // 2: Front-Top-Right
      center + glm::vec3(-half_cube_size,  half_cube_size,  half_cube_size), // 3: Front-Top-Left
      center + glm::vec3(-half_cube_size, -half_cube_size, -half_cube_size), // 4: Back-Bottom-Left
      center + glm::vec3( half_cube_size, -half_cube_size, -half_cube_size), // 5: Back-Bottom-Right
      center + glm::vec3( half_cube_size,  half_cube_size, -half_cube_size), // 6: Back-Top-Right
      center + glm::vec3(-half_cube_size,  half_cube_size, -half_cube_size)  // 7: Back-Top-Left
  };

  // Define the 12 triangles (36 indices) to draw the 6 faces
  std::vector<unsigned int> indices = {
      0, 1, 2,  2, 3, 0,  // Front  (+Z)
      1, 5, 6,  6, 2, 1,  // Right  (+X)
      5, 4, 7,  7, 6, 5,  // Back   (-Z)
      4, 0, 3,  3, 7, 4,  // Left   (-X)
      3, 2, 6,  6, 7, 3,  // Top    (+Y)
      4, 5, 1,  1, 0, 4   // Bottom (-Y)
  };

  // Send the cube to the GPU
  if (cube_VAO_ == 0) glGenVertexArrays(1, &cube_VAO_);
  glBindVertexArray(cube_VAO_);

  if (cube_VBO_vertices_ == 0) glGenBuffers(1, &cube_VBO_vertices_);
  glBindBuffer(GL_ARRAY_BUFFER, cube_VBO_vertices_);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glEnableVertexAttribArray(0);

  if (cube_VBO_indices_ == 0) glGenBuffers(1, &cube_VBO_indices_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cube_VBO_indices_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

  glBindVertexArray(0);
}
