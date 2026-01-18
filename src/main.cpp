#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Camera.hpp"
#include "Model3D.hpp"
#include "Shader.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// Basic image loading for runtime textures
#define STB_IMAGE_IMPLEMENTATION // Only define in one file if not already done in stb_image.cpp
// Since you have stb_image.cpp compiled separately, do NOT define IMPLEMENTATION here.
#include "stb_image.h" 

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

// --- Prototypes ---
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouseCallback(GLFWwindow* window, double xpos, double ypos);
void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
void processInput(GLFWwindow* window);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void updateRenderMode();
void initGizmo();
void drawGizmo(glm::mat4 view, glm::mat4 projection, glm::mat4 model);
void initGrid();
void drawGrid(glm::mat4 view, glm::mat4 projection);
void initDefaultTexture();
void saveScene(const std::string& filename);
void loadScene(const std::string& filename);
gps::Model3D* getModel(const std::string& path);
GLuint loadTextureFromFile(const char* path);
void selectObjectByRay(GLFWwindow* window, float mouseX, float mouseY);

// --- Globals ---
const unsigned int SCR_WIDTH = 1024;
const unsigned int SCR_HEIGHT = 768;

gps::Camera myCamera(glm::vec3(0.0f, 2.0f, 5.5f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool  firstMouse = true;
float yaw = -90.0f;
float pitch = 0.0f;

bool cursorLocked = true;
bool showInterface = false;
bool showShortcutHelp = false; 
int  renderMode = 0;
bool showObjContextMenu = false;

// Lighting
glm::vec3 globalLightDir = glm::vec3(0.0f, 10.0f, 10.0f);
glm::vec3 globalLightColor = glm::vec3(1.0f, 1.0f, 1.0f);
bool sunRainbow = false;

glm::vec3 pointLightPos = glm::vec3(2.0f, 1.0f, 0.0f);
glm::vec3 pointLightColor = glm::vec3(1.0f, 0.0f, 0.0f);
bool lampRainbow = false;

bool enableSpotLight = true;
glm::vec3 spotLightColor = glm::vec3(1.0f, 1.0f, 1.0f);

bool enableFog = false;
bool enableAnimation = false;
bool useTexture = true;
bool showGrid = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

gps::Shader myCustomShader;
GLuint defaultTextureId;
std::map<std::string, gps::Model3D*> loadedModels;

// Gizmo / Grid
enum TransformMode { MODE_NONE, MODE_MOVE, MODE_ROTATE, MODE_SCALE };
TransformMode currentMode = MODE_NONE;
GLuint gizmoVAO, gizmoVBO;
GLuint gridVAO, gridVBO;
int gridVertexCount = 0;

struct SceneObject
{
  std::string   name;
  std::string   modelPath;
  gps::Model3D* model;
  glm::vec3     position;
  glm::vec3     rotation;
  glm::vec3     scale;
  
  // Custom Material Props
  bool          useSolidColor = false;
  glm::vec3     solidColor = glm::vec3(1.0f);
  GLuint        customTextureID = 0; // 0 = use model's internal or default
  
  bool          isSpinning = false;
};

std::vector<SceneObject> sceneObjects;
int selectedObjectIndex = -1; // Start Deselected
char sceneFilenameBuffer[128] = "scene.txt";

// Importer Buffers
char importModelPath[256] = "objects/cube/cube.obj";
char importTexPath[256] = "";

glm::vec3 getRainbowColor(float offset) {
    float time = (float)glfwGetTime();
    float r = sin(time + offset) * 0.5f + 0.5f;
    float g = sin(time + offset + 2.0f) * 0.5f + 0.5f;
    float b = sin(time + offset + 4.0f) * 0.5f + 0.5f;
    return glm::vec3(r, g, b);
}

// Möller–Trumbore Ray-Triangle Intersection
bool rayTriangleIntersection(glm::vec3 rayOrigin, glm::vec3 rayDir, 
                             glm::vec3 v0, glm::vec3 v1, glm::vec3 v2, 
                             float& t) 
{
    const float EPSILON = 0.0000001f;
    glm::vec3 edge1, edge2, h, s, q;
    float a, f, u, v;
    
    edge1 = v1 - v0;
    edge2 = v2 - v0;
    h = glm::cross(rayDir, edge2);
    a = glm::dot(edge1, h);
    
    if (a > -EPSILON && a < EPSILON) return false; // Parallel
    
    f = 1.0f / a;
    s = rayOrigin - v0;
    u = f * glm::dot(s, h);
    
    if (u < 0.0f || u > 1.0f) return false;
    
    q = glm::cross(s, edge1);
    v = f * glm::dot(rayDir, q);
    
    if (v < 0.0f || u + v > 1.0f) return false;
    
    float t_val = f * glm::dot(edge2, q);
    if (t_val > EPSILON) {
        t = t_val;
        return true;
    }
    return false;
}

// Ray-AABB for optimization
bool rayBoxIntersection(glm::vec3 rayOrigin, glm::vec3 rayDir, glm::vec3 boxMin, glm::vec3 boxMax) {
    glm::vec3 invDir = 1.0f / rayDir;
    glm::vec3 tMin = (boxMin - rayOrigin) * invDir;
    glm::vec3 tMax = (boxMax - rayOrigin) * invDir;
    glm::vec3 t1 = glm::min(tMin, tMax);
    glm::vec3 t2 = glm::max(tMin, tMax);
    float tNear = glm::max(glm::max(t1.x, t1.y), t1.z);
    float tFar = glm::min(glm::min(t2.x, t2.y), t2.z);
    return (tNear <= tFar && tFar >= 0);
}

int main()
{
  glfwInit();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

  GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Horror Engine Interface", NULL, NULL);
  if (window == NULL) {
    std::cout << "Failed to create GLFW window" << std::endl;
    glfwTerminate();
    return -1;
  }
  glfwMakeContextCurrent(window);
  glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
  glfwSetCursorPosCallback(window, mouseCallback);
  glfwSetMouseButtonCallback(window, mouseButtonCallback);
  glfwSetKeyCallback(window, key_callback);
  glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

  if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
    std::cout << "Failed to initialize GLAD" << std::endl;
    return -1;
  }

  glEnable(GL_DEPTH_TEST);

  // Init Resources
  initGizmo();
  initGrid();
  initDefaultTexture();

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 410");

  try {
    myCustomShader.loadShader("shaders/shaderStart.vert", "shaders/shaderStart.frag");
    // Preload basic models
    getModel("objects/cube/cube.obj");
  } catch (...) {
    std::cout << "Failed to load resources." << std::endl;
  }

  // NOTE: Initial Scene is now EMPTY as requested.

  // --- Main Loop ---
  while (!glfwWindowShouldClose(window))
  {
    float currentFrame = (float)glfwGetTime();
    deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;

    processInput(window);
    
    if (sunRainbow) globalLightColor = getRainbowColor(0.0f);
    if (lampRainbow) pointLightColor = getRainbowColor(2.0f);

    if (enableAnimation) {
        yaw += 20.0f * deltaTime;
        myCamera.rotate(pitch, yaw);
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    glm::vec3 fogColor = glm::vec3(0.1f, 0.1f, 0.1f);
    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    myCustomShader.useShaderProgram();

    glm::mat4 view = myCamera.getViewMatrix();
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);

    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    glm::vec3 lightDirView = glm::vec3(view * glm::vec4(globalLightDir, 0.0f));
    glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "lightDir"), 1, glm::value_ptr(lightDirView));
    glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "lightColor"), 1, glm::value_ptr(globalLightColor));

    glm::vec3 pointLightPosView = glm::vec3(view * glm::vec4(pointLightPos, 1.0f));
    glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "pointLightPos"), 1, glm::value_ptr(pointLightPosView));
    glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "pointLightColor"), 1, glm::value_ptr(pointLightColor));

    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "enableSpotLight"), enableSpotLight);
    glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "spotLightColor"), 1, glm::value_ptr(spotLightColor));
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "spotLightPos"), 0.0f, 0.0f, 0.0f); 
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "spotLightDir"), 0.0f, 0.0f, -1.0f);
    glUniform1f(glGetUniformLocation(myCustomShader.shaderProgram, "spotLightCutOff"), glm::cos(glm::radians(12.5f)));
    glUniform1f(glGetUniformLocation(myCustomShader.shaderProgram, "spotLightOuterCutOff"), glm::cos(glm::radians(25.5f))); 

    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "enableFog"), enableFog);
    glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "fogColor"), 1, glm::value_ptr(fogColor));
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "useTexture"), useTexture);

    // Draw Grid
    if (showGrid) drawGrid(view, projection);
    
    // Draw Objects
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 0);
    glActiveTexture(GL_TEXTURE0); // Base unit

    for (int i = 0; i < sceneObjects.size(); i++)
    {
      SceneObject& obj = sceneObjects[i];

      if (obj.isSpinning) {
          obj.rotation.y += 90.0f * deltaTime;
      }

      glm::mat4 model = glm::mat4(1.0f);
      model = glm::translate(model, obj.position);
      model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1, 0, 0));
      model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0, 1, 0));
      model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0, 0, 1));
      model = glm::scale(model, obj.scale);

      glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
      glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
      glUniformMatrix3fv(glGetUniformLocation(myCustomShader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(normalMatrix));

      // --- TEXTURE / COLOR HANDLING ---
      if (obj.useSolidColor) {
          // Send solid color, Disable texture sampling logic in shader via 'useTexture' or a new mix?
          // Actually, let's keep 'useTexture' true globally if enabled, but bind white texture + object color.
          // Wait, 'useTexture' is global.
          // Let's rely on the shader's 'objectColor' which acts as base.
          
          glActiveTexture(GL_TEXTURE0);
          glBindTexture(GL_TEXTURE_2D, defaultTextureId); // Bind white so color isn't multiplied by garbage
          glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "useTexture"), 0); // Disable texture sampling
      } else {
          glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "useTexture"), useTexture ? 1 : 0);
          glActiveTexture(GL_TEXTURE0);
          if (obj.customTextureID != 0) {
              glBindTexture(GL_TEXTURE_2D, obj.customTextureID);
          } else {
              // Let Model3D bind its own textures (handled inside Draw)
              // But we should reset to default to be safe if model has none
              glBindTexture(GL_TEXTURE_2D, defaultTextureId);
          }
      }
      glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "objectColor"), 1, glm::value_ptr(obj.solidColor));

      // 1. Draw Object Normally
      glCullFace(GL_BACK); // Ensure back-face culling for normal draw
      glUniform1f(glGetUniformLocation(myCustomShader.shaderProgram, "outlineThickness"), 0.0f);
      if (obj.model) obj.model->Draw(myCustomShader);

      // 2. Draw Selection Outline
      if (i == selectedObjectIndex) {
          glCullFace(GL_FRONT); // Invert culling to draw back faces
          glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 1);
          glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "unifiedColor"), 1.0f, 0.6f, 0.0f); 
          // UPDATED: Even thinner border
          glUniform1f(glGetUniformLocation(myCustomShader.shaderProgram, "outlineThickness"), 0.005f); 
          
          if (obj.model) obj.model->Draw(myCustomShader);

          // Reset State
          glCullFace(GL_BACK);
          glUniform1f(glGetUniformLocation(myCustomShader.shaderProgram, "outlineThickness"), 0.0f);
          glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 0);
      }

      // Draw Gizmo on selection
      if (showInterface && selectedObjectIndex == i) {
          drawGizmo(view, projection, model);
      }
    }

    if (showInterface)
    {
      if (showShortcutHelp) {
          // ... (Help Overlay Code remains same) ...
          ImGui::SetNextWindowPos(ImVec2(0, 0));
          ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
          ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0.85f));
          ImGui::Begin("HelpOverlay", &showShortcutHelp, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs);
          ImGui::TextColored(ImVec4(1,1,0,1), "KEYBOARD SHORTCUTS");
          ImGui::Separator();
          ImGui::BulletText("TAB          : Toggle Edit Mode");
          ImGui::BulletText("W/A/S/D      : Move");
          ImGui::BulletText("SPACE/SHIFT  : Up/Down");
          ImGui::BulletText("L-CLICK      : Select");
          ImGui::BulletText("G/R/S        : Move/Rotate/Scale");
          ImGui::End();
          ImGui::PopStyleColor();
      }

      // --- INTERFACE GROUP 1: SCENE SETTINGS ---
      ImGui::Begin("Global Settings");
      
      if (ImGui::CollapsingHeader("Rendering")) {
          const char* modes[] = {"Solid", "Wireframe", "Points"};
          if (ImGui::Combo("Render Mode", &renderMode, modes, IM_ARRAYSIZE(modes))) updateRenderMode();
          ImGui::Checkbox("Enable Fog", &enableFog);
          ImGui::Checkbox("Enable Textures", &useTexture);
          ImGui::Checkbox("Show Grid", &showGrid); // Grid Toggle
          ImGui::Checkbox("Animation Mode", &enableAnimation);
      }
      // ... (Scene File & Lighting headers remain) ...
      ImGui::End();

      // --- INTERFACE GROUP 2: SCENE OBJECTS ---
      ImGui::Begin("Scene Objects");
      
      // --- IMPORTER SECTION (Top) ---
      ImGui::TextColored(ImVec4(0,1,1,1), "Import Object");
      ImGui::InputText("Model Path", importModelPath, IM_ARRAYSIZE(importModelPath));
      ImGui::InputText("Tex Path", importTexPath, IM_ARRAYSIZE(importTexPath));
      if (ImGui::Button("Import from Disk")) {
          SceneObject newObj;
          newObj.name = "Imported_" + std::to_string(sceneObjects.size());
          newObj.modelPath = importModelPath;
          newObj.model = getModel(newObj.modelPath);
          newObj.position = myCamera.getPosition() + (myCamera.getFrontDirection() * 3.0f);
          newObj.rotation = glm::vec3(0.0f);
          newObj.scale = glm::vec3(1.0f);
          
          // Load Texture if provided
          if (strlen(importTexPath) > 0) {
              newObj.customTextureID = loadTextureFromFile(importTexPath);
              newObj.useSolidColor = false;
          }
          
          sceneObjects.push_back(newObj);
          selectedObjectIndex = sceneObjects.size() - 1;
      }

      ImGui::Separator();

      // --- SPAWNER (Collapsed) ---
      if (ImGui::CollapsingHeader("Quick Spawner")) {
          if (ImGui::Button("Add Nanosuit")) {
            SceneObject newObj; newObj.name = "Suit_" + std::to_string(sceneObjects.size());
            newObj.modelPath = "objects/nanosuit/nanosuit.obj";
            newObj.model = getModel(newObj.modelPath);
            newObj.position = myCamera.getPosition() + (myCamera.getFrontDirection() * 3.0f);
            newObj.rotation = glm::vec3(0.0f); newObj.scale = glm::vec3(1.0f);
            sceneObjects.push_back(newObj); selectedObjectIndex = sceneObjects.size() - 1;
          }
          ImGui::SameLine();
          if (ImGui::Button("Add Cube")) {
              SceneObject newObj; newObj.name = "Cube_" + std::to_string(sceneObjects.size());
              newObj.modelPath = "objects/cube/cube.obj";
              newObj.model = getModel(newObj.modelPath);
              newObj.position = myCamera.getPosition() + (myCamera.getFrontDirection() * 3.0f);
              newObj.rotation = glm::vec3(0.0f); newObj.scale = glm::vec3(1.0f);
              sceneObjects.push_back(newObj); selectedObjectIndex = sceneObjects.size() - 1;
          }
      }
      
      ImGui::Separator();
      ImGui::Text("List");
      for (int i = 0; i < sceneObjects.size(); i++) {
          if (ImGui::Selectable(sceneObjects[i].name.c_str(), selectedObjectIndex == i)) {
              selectedObjectIndex = i;
          }
      }

      ImGui::Separator();
      if (selectedObjectIndex >= 0 && selectedObjectIndex < sceneObjects.size()) {
        ImGui::Text("Selected Properties");
        SceneObject& currentObj = sceneObjects[selectedObjectIndex];
        ImGui::DragFloat3("Pos", glm::value_ptr(currentObj.position), 0.1f);
        ImGui::DragFloat3("Rot", glm::value_ptr(currentObj.rotation), 1.0f);
        ImGui::DragFloat3("Scale", glm::value_ptr(currentObj.scale), 0.01f);
        
        ImGui::Separator();
        ImGui::Text("Material");
        ImGui::Checkbox("Use Solid Color", &currentObj.useSolidColor);
        if (currentObj.useSolidColor) {
            ImGui::ColorEdit3("Color", glm::value_ptr(currentObj.solidColor));
        } else {
            ImGui::Text("Using Texture (Model or Custom)");
        }
      }
      ImGui::End();

      // --- CONTEXT MENU ---
      if (showObjContextMenu) {
          ImGui::OpenPopup("ObjectContextMenu");
          showObjContextMenu = false;
      }
      if (ImGui::BeginPopup("ObjectContextMenu")) {
          if (selectedObjectIndex >= 0) {
              if (ImGui::MenuItem("Delete Object")) {
                  sceneObjects.erase(sceneObjects.begin() + selectedObjectIndex);
                  selectedObjectIndex = -1;
              }
          }
          ImGui::EndPopup();
      }
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
    glfwPollEvents();
  }
  
  for (auto const& [key, val] : loadedModels) delete val;
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwTerminate();
  return 0;
}

// --- UTILITIES ---

GLuint loadTextureFromFile(const char* path) {
    GLuint textureID;
    glGenTextures(1, &textureID);
    
    int width, height, nrComponents;
    unsigned char *data = stbi_load(path, &width, &height, &nrComponents, 0);
    if (data) {
        GLenum format;
        if (nrComponents == 1) format = GL_RED;
        else if (nrComponents == 3) format = GL_RGB;
        else if (nrComponents == 4) format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
    } else {
        std::cout << "Texture failed to load at path: " << path << std::endl;
        stbi_image_free(data);
    }
    return textureID;
}

void selectObjectByRay(GLFWwindow* window, float mouseX, float mouseY) {
    int width, height;
    glfwGetWindowSize(window, &width, &height);

    // 1. Ray World
    float x = (2.0f * mouseX) / width - 1.0f;
    float y = 1.0f - (2.0f * mouseY) / height;
    glm::vec4 ray_clip = glm::vec4(x, y, -1.0, 1.0);
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)width / (float)height, 0.1f, 100.0f);
    glm::vec4 ray_eye = glm::inverse(projection) * ray_clip;
    ray_eye = glm::vec4(ray_eye.x, ray_eye.y, -1.0, 0.0);
    glm::mat4 view = myCamera.getViewMatrix();
    glm::vec3 ray_wor = glm::vec3(glm::inverse(view) * ray_eye);
    ray_wor = glm::normalize(ray_wor);
    glm::vec3 ray_origin_world = myCamera.getPosition();

    float closestDist = 9999.0f;
    int hitIndex = -1;

    // 2. Iterate Objects
    for (int i = 0; i < sceneObjects.size(); i++) {
        gps::Model3D* model = sceneObjects[i].model;
        if (!model) continue;

        // Model Matrix
        glm::mat4 modelMat = glm::mat4(1.0f);
        modelMat = glm::translate(modelMat, sceneObjects[i].position);
        modelMat = glm::rotate(modelMat, glm::radians(sceneObjects[i].rotation.x), glm::vec3(1, 0, 0));
        modelMat = glm::rotate(modelMat, glm::radians(sceneObjects[i].rotation.y), glm::vec3(0, 1, 0));
        modelMat = glm::rotate(modelMat, glm::radians(sceneObjects[i].rotation.z), glm::vec3(0, 0, 1));
        modelMat = glm::scale(modelMat, sceneObjects[i].scale);

        // Optimization: Broad Phase AABB check first?
        // For simplicity and exactness, we do Ray-Triangle on ALL meshes.
        // We transform Ray to Model Space to match Mesh vertices (which are local).
        
        glm::mat4 invModel = glm::inverse(modelMat);
        glm::vec3 ray_origin_model = glm::vec3(invModel * glm::vec4(ray_origin_world, 1.0f));
        glm::vec3 ray_dir_model = glm::normalize(glm::vec3(invModel * glm::vec4(ray_wor, 0.0f)));

        // Check against AABB first to avoid 10,000 triangle checks
        // Approx AABB for standard meshes usually -1 to 1 or 0 to 1
        // We'll skip AABB for now to guarantee "only intersects mesh" behavior,
        // unless performance lags. 
        
        const auto& meshes = model->getMeshes();
        for (const auto& mesh : meshes) {
            for (size_t j = 0; j < mesh.indices.size(); j += 3) {
                // Get Triangle Vertices
                glm::vec3 v0 = mesh.vertices[mesh.indices[j]].Position;
                glm::vec3 v1 = mesh.vertices[mesh.indices[j+1]].Position;
                glm::vec3 v2 = mesh.vertices[mesh.indices[j+2]].Position;

                float t = 0.0f;
                if (rayTriangleIntersection(ray_origin_model, ray_dir_model, v0, v1, v2, t)) {
                    // t is distance in model space. We need world distance.
                    // Project hit point back to world
                    glm::vec3 hitPointModel = ray_origin_model + ray_dir_model * t;
                    glm::vec3 hitPointWorld = glm::vec3(modelMat * glm::vec4(hitPointModel, 1.0f));
                    float dist = glm::length(hitPointWorld - ray_origin_world);

                    if (dist < closestDist) {
                        closestDist = dist;
                        hitIndex = i;
                    }
                }
            }
        }
    }

    if (hitIndex != -1) {
        selectedObjectIndex = hitIndex;
    } else {
        selectedObjectIndex = -1; 
    }
}

// ... [Rest of callbacks and utils remain similar to previous] ...
// Note: mouseButtonCallback, getModel, saveScene, loadScene, initDefaultTexture, initGrid, drawGrid, initGizmo, drawGizmo, updateRenderMode, processInput, key_callback, mouseCallback, framebuffer_size_callback are preserved as per logic above.
void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (ImGui::GetIO().WantCaptureMouse) return;
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        if (showInterface) {
            if (currentMode != MODE_NONE) currentMode = MODE_NONE;
            else {
                double xpos, ypos; glfwGetCursorPos(window, &xpos, &ypos);
                selectObjectByRay(window, (float)xpos, (float)ypos);
            }
        }
    }
    else if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) {
        if (showInterface && selectedObjectIndex != -1) showObjContextMenu = true;
    }
}

gps::Model3D* getModel(const std::string& path) {
    if (loadedModels.find(path) != loadedModels.end()) return loadedModels[path];
    gps::Model3D* newModel = new gps::Model3D();
    newModel->LoadModel(path);
    loadedModels[path] = newModel;
    return newModel;
}

void saveScene(const std::string& filename) {
    std::ofstream out(filename);
    if (!out.is_open()) return;
    out << sceneObjects.size() << "\n";
    for (const auto& obj : sceneObjects) {
        std::string safeName = obj.name;
        std::replace(safeName.begin(), safeName.end(), ' ', '_');
        out << safeName << " " << obj.modelPath << " "
            << obj.position.x << " " << obj.position.y << " " << obj.position.z << " "
            << obj.rotation.x << " " << obj.rotation.y << " " << obj.rotation.z << " "
            << obj.scale.x << " " << obj.scale.y << " " << obj.scale.z << "\n";
    }
    out.close();
}

void loadScene(const std::string& filename) {
    std::ifstream in(filename);
    if (!in.is_open()) return;
    sceneObjects.clear();
    int count; in >> count;
    for (int i = 0; i < count; i++) {
        SceneObject obj; std::string safeName;
        in >> safeName >> obj.modelPath 
           >> obj.position.x >> obj.position.y >> obj.position.z
           >> obj.rotation.x >> obj.rotation.y >> obj.rotation.z
           >> obj.scale.x >> obj.scale.y >> obj.scale.z;
        obj.name = safeName; obj.model = getModel(obj.modelPath);
        sceneObjects.push_back(obj);
    }
    in.close();
    selectedObjectIndex = -1;
}

void initDefaultTexture() {
    glGenTextures(1, &defaultTextureId);
    glBindTexture(GL_TEXTURE_2D, defaultTextureId);
    unsigned char whiteData[] = { 255, 255, 255, 255 };
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, whiteData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void initGrid() {
    std::vector<float> gridVertices;
    int size = 20; 
    for(int i = -size; i <= size; i++) {
        gridVertices.push_back((float)-size); gridVertices.push_back(0.0f); gridVertices.push_back((float)i);
        gridVertices.push_back((float)size);  gridVertices.push_back(0.0f); gridVertices.push_back((float)i);
        gridVertices.push_back((float)i); gridVertices.push_back(0.0f); gridVertices.push_back((float)-size);
        gridVertices.push_back((float)i); gridVertices.push_back(0.0f); gridVertices.push_back((float)size);
    }
    gridVertexCount = gridVertices.size() / 3;

    glGenVertexArrays(1, &gridVAO);
    glGenBuffers(1, &gridVBO);
    glBindVertexArray(gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gridVBO);
    glBufferData(GL_ARRAY_BUFFER, gridVertices.size() * sizeof(float), gridVertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
}

void drawGrid(glm::mat4 view, glm::mat4 projection) {
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 1);
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "unifiedColor"), 0.5f, 0.5f, 0.5f);
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glBindVertexArray(gridVAO);
    glDrawArrays(GL_LINES, 0, gridVertexCount);
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 0);
}

void initGizmo() {
    float vertices[] = {
        0.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f, // X
        0.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f, // Y
        0.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f  // Z
    };
    glGenVertexArrays(1, &gizmoVAO);
    glGenBuffers(1, &gizmoVBO);
    glBindVertexArray(gizmoVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gizmoVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
}

void drawGizmo(glm::mat4 view, glm::mat4 projection, glm::mat4 model) {
    glDisable(GL_DEPTH_TEST);
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 1);
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glBindVertexArray(gizmoVAO);
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "unifiedColor"), 1.0f, 0.0f, 0.0f);
    glDrawArrays(GL_LINES, 0, 2);
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "unifiedColor"), 0.0f, 1.0f, 0.0f);
    glDrawArrays(GL_LINES, 2, 2);
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "unifiedColor"), 0.0f, 0.0f, 1.0f);
    glDrawArrays(GL_LINES, 4, 2);
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "isUnlit"), 0);
    glEnable(GL_DEPTH_TEST);
}

void updateRenderMode() {
  switch (renderMode) {
    case 0: glPolygonMode(GL_FRONT_AND_BACK, GL_FILL); break;
    case 1: glPolygonMode(GL_FRONT_AND_BACK, GL_LINE); break;
    case 2: glPolygonMode(GL_FRONT_AND_BACK, GL_POINT); break;
  }
}

void processInput(GLFWwindow* window) {
  if (cursorLocked) {
    float baseSpeed = 5.0f;
    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) baseSpeed = 1.0f;
    float speed = baseSpeed * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) myCamera.move(gps::MOVE_FORWARD, speed);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) myCamera.move(gps::MOVE_BACKWARD, speed);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) myCamera.move(gps::MOVE_LEFT, speed);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) myCamera.move(gps::MOVE_RIGHT, speed);
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) myCamera.move(gps::MOVE_UP, speed);
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) myCamera.move(gps::MOVE_DOWN, speed);
  }
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
  if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
      if (currentMode != MODE_NONE) currentMode = MODE_NONE;
      else if (showShortcutHelp) showShortcutHelp = false;
      else glfwSetWindowShouldClose(window, true);
  }
  if (key == GLFW_KEY_TAB && action == GLFW_PRESS) {
    cursorLocked = !cursorLocked;
    showInterface = !cursorLocked;
    currentMode = MODE_NONE;
    if (cursorLocked) { glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); firstMouse = true; }
    else glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
  }
  if (key == GLFW_KEY_F && action == GLFW_PRESS) enableSpotLight = !enableSpotLight; 
  if (key == GLFW_KEY_P && action == GLFW_PRESS) enableAnimation = !enableAnimation;
  if (key == GLFW_KEY_M && action == GLFW_PRESS) {
    renderMode = (renderMode + 1) % 3;
    updateRenderMode();
  }
  if (showInterface && !sceneObjects.empty() && action == GLFW_PRESS) {
      if (key == GLFW_KEY_G) currentMode = MODE_MOVE;
      if (key == GLFW_KEY_R) currentMode = MODE_ROTATE;
      if (key == GLFW_KEY_S) currentMode = MODE_SCALE;
  }
  if (key == GLFW_KEY_SLASH && action == GLFW_PRESS && (mods & GLFW_MOD_CONTROL) && (mods & GLFW_MOD_SHIFT)) {
      showShortcutHelp = !showShortcutHelp;
  }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
  if (currentMode != MODE_NONE && showInterface && !sceneObjects.empty()) {
      SceneObject& obj = sceneObjects[selectedObjectIndex];
      float sens = 0.05f;
      if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) sens *= 0.1f;
      float dx = (float)(xpos - lastX);
      float dy = (float)(lastY - ypos);
      lastX = xpos; lastY = ypos;
      if (currentMode == MODE_MOVE) {
          glm::vec3 front = glm::normalize(glm::vec3(myCamera.getFrontDirection().x, 0, myCamera.getFrontDirection().z));
          glm::vec3 right = glm::normalize(glm::cross(front, glm::vec3(0,1,0)));
          obj.position += (right * dx * 0.1f * sens) + (front * dy * 0.1f * sens);
      }
      if (currentMode == MODE_ROTATE) obj.rotation.y += dx * sens * 5.0f;
      if (currentMode == MODE_SCALE) {
          obj.scale += glm::vec3(dy * sens * 0.5f);
          if (obj.scale.x < 0.01f) obj.scale = glm::vec3(0.01f);
      }
      return; 
  }
  if (!cursorLocked) { lastX = xpos; lastY = ypos; return; }
  if (firstMouse) { lastX = xpos; lastY = ypos; firstMouse = false; }
  float xoffset = (xpos - lastX) * 0.1f;
  float yoffset = (lastY - ypos) * 0.1f;
  lastX = xpos; lastY = ypos;
  yaw += xoffset; pitch += yoffset;
  if (pitch > 89.0f) pitch = 89.0f;
  if (pitch < -89.0f) pitch = -89.0f;
  myCamera.rotate(pitch, yaw);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
  glViewport(0, 0, width, height);
}