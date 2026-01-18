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
#include "stb_image.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <map>
#include <algorithm>
#include <limits>
#include <string>
#include <cstring>

#ifdef _WIN32
    #include <windows.h>
    #include <commdlg.h>
    #undef APIENTRY 
#else
    #include <cstdio>
    #include <memory>
    #include <array>
#endif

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
void initShadowMap();
void initSkybox(); // [NEW]
void drawSkybox(glm::mat4 view, glm::mat4 projection); // [NEW]
void updateDayNightCycle(); // [NEW]
void saveScene(const std::string& filename);
void loadScene(const std::string& filename);
gps::Model3D* getModel(const std::string& path);
void selectObjectByRay(GLFWwindow* window, float mouseX, float mouseY);
GLuint loadTextureFromDisk(const char* path);
void drawSceneObjects(gps::Shader& shader, bool isShadowPass);
std::string OpenFileDialog();

// --- Globals ---
const unsigned int SCR_WIDTH = 1024;
const unsigned int SCR_HEIGHT = 768;
const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;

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
glm::vec3 globalLightDir = glm::vec3(5.0f, 10.0f, 5.0f);
glm::vec3 globalLightColor = glm::vec3(1.0f, 1.0f, 1.0f);
bool sunRainbow = false;

// Day/Night Cycle Globals
bool enableDayNightCycle = true;
float timeOfDay = 12.0f; // 0.0 to 24.0, starts at Noon
float timeSpeed = 1.0f;

glm::vec3 pointLightPos = glm::vec3(2.0f, 1.0f, 0.0f);
glm::vec3 pointLightColor = glm::vec3(1.0f, 0.0f, 0.0f);
bool lampRainbow = false;

bool enableSpotLight = true;
glm::vec3 spotLightColor = glm::vec3(1.0f, 1.0f, 1.0f);

bool enableFog = false;
glm::vec3 fogColor = glm::vec3(0.1f, 0.1f, 0.1f); // Fog adapts to sky
bool enableAnimation = false;
bool useTexture = true;
bool showGrid = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

gps::Shader myCustomShader;
gps::Shader shadowMapShader;
gps::Shader skyboxShader; // [NEW]

GLuint defaultTextureId;
GLuint depthMapFBO;
GLuint depthMap;
GLuint skyboxVAO, skyboxVBO; // [NEW]

std::map<std::string, gps::Model3D*> loadedModels;

enum TransformMode { MODE_NONE, MODE_MOVE, MODE_ROTATE, MODE_SCALE };
TransformMode currentMode = MODE_NONE;
GLuint gizmoVAO, gizmoVBO;
GLuint gridVAO, gridVBO;
int gridVertexCount = 0;

char importModelPath[256] = "objects/nanosuit/nanosuit.obj";
char importTexPath[256] = "";
float importSolidColor[3] = {1.0f, 1.0f, 1.0f};
int importMode = 0; 

struct SceneObject
{
  std::string   name;
  std::string   modelPath;
  gps::Model3D* model;
  glm::vec3     position;
  glm::vec3     rotation;
  glm::vec3     scale;
  bool          isSpinning = false;
  
  bool          useCustomTexture = false;
  GLuint        customTextureID = 0;
  glm::vec3     solidColor = glm::vec3(1.0f);
  bool          isSolidColor = false;
};

std::vector<SceneObject> sceneObjects;
int selectedObjectIndex = -1; 
char sceneFilenameBuffer[128] = "scene.txt";

// --- FILE DIALOG IMPLEMENTATION ---
std::string OpenFileDialog() {
#ifdef _WIN32
    OPENFILENAMEA ofn;
    char szFile[260] = { 0 };
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = "All Files\0*.*\0Object Files\0*.obj;*.fbx;*.gltf\0Texture Files\0*.png;*.jpg;*.tga\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn) == TRUE) return std::string(ofn.lpstrFile);
#elif __linux__
    char buffer[1024];
    std::string result = "";
    FILE* pipe = popen("zenity --file-selection --title=\"Select File\"", "r");
    if (!pipe) return "";
    if (fgets(buffer, sizeof(buffer), pipe) != nullptr) result = buffer;
    pclose(pipe);
    if (!result.empty() && result.back() == '\n') result.pop_back();
    return result;
#endif
    return "";
}

glm::vec3 getRainbowColor(float offset) {
    float time = (float)glfwGetTime();
    return glm::vec3(sin(time + offset) * 0.5f + 0.5f,
                     sin(time + offset + 2.0f) * 0.5f + 0.5f,
                     sin(time + offset + 4.0f) * 0.5f + 0.5f);
}

// Precise Möller–Trumbore Ray-Triangle Intersection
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
    if (a > -EPSILON && a < EPSILON) return false;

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

bool rayBoxIntersection(glm::vec3 rayOrigin, glm::vec3 rayDir, glm::vec3 boxMin, glm::vec3 boxMax, float& t) {
    glm::vec3 invDir = 1.0f / rayDir;
    glm::vec3 tMin = (boxMin - rayOrigin) * invDir;
    glm::vec3 tMax = (boxMax - rayOrigin) * invDir;
    glm::vec3 t1 = glm::min(tMin, tMax);
    glm::vec3 t2 = glm::max(tMin, tMax);
    float tNear = glm::max(glm::max(t1.x, t1.y), t1.z);
    float tFar = glm::min(glm::min(t2.x, t2.y), t2.z);
    if (tNear > tFar || tFar < 0) return false;
    t = tNear;
    return true;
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

  // ENABLE STENCIL TEST FOR OUTLINE
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_STENCIL_TEST);
  glEnable(GL_CULL_FACE);
  glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

  initGizmo();
  initGrid();
  initSkybox(); // [NEW] Init Skybox
  initDefaultTexture();
  initShadowMap();

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 410");

  try {
    myCustomShader.loadShader("shaders/shaderStart.vert", "shaders/shaderStart.frag");
    shadowMapShader.loadShader("shaders/shadowMap.vert", "shaders/shadowMap.frag");
    skyboxShader.loadShader("shaders/skybox.vert", "shaders/skybox.frag"); // [NEW]
    getModel("objects/nanosuit/nanosuit.obj");
    getModel("objects/cube/cube.obj");
  } catch (...) {}

  selectedObjectIndex = -1;

  while (!glfwWindowShouldClose(window))
  {
    float currentFrame = (float)glfwGetTime();
    deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;

    processInput(window);
    
    // Day/Night Logic
    if (enableDayNightCycle) {
        timeOfDay += deltaTime * timeSpeed;
        if (timeOfDay > 24.0f) timeOfDay -= 24.0f;
    }
    updateDayNightCycle(); // [NEW] Updates lighting and fog based on time

    if (sunRainbow && !enableDayNightCycle) globalLightColor = getRainbowColor(0.0f);
    if (lampRainbow) pointLightColor = getRainbowColor(2.0f);

    if (enableAnimation) {
        yaw += 20.0f * deltaTime;
        myCamera.rotate(pitch, yaw);
    }

    // --- 1. SHADOW PASS ---
    // Update light matrix to follow sun
    glm::mat4 lightProjection = glm::ortho(-20.0f, 20.0f, -20.0f, 20.0f, 1.0f, 50.0f);
    glm::mat4 lightView = glm::lookAt(globalLightDir * 5.0f, glm::vec3(0.0f), glm::vec3(0.0, 1.0, 0.0));
    glm::mat4 lightSpaceMatrix = lightProjection * lightView;

    shadowMapShader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(shadowMapShader.shaderProgram, "lightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));

    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
    glCullFace(GL_FRONT); 
    drawSceneObjects(shadowMapShader, true);
    glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // --- 2. RENDER PASS ---
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // Clear background to current Fog Color (which matches sky)
    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    myCustomShader.useShaderProgram();

    glm::mat4 view = myCamera.getViewMatrix();
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)width / (float)height, 0.1f, 100.0f);

    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "lightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));

    // Lighting Uniforms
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

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "shadowMap"), 1);

    if (showGrid) drawGrid(view, projection);
    
    drawSceneObjects(myCustomShader, false);

    // Draw Skybox Last (optimization)
    drawSkybox(view, projection);

    if (showInterface && selectedObjectIndex != -1 && selectedObjectIndex < sceneObjects.size()) {
        SceneObject& obj = sceneObjects[selectedObjectIndex];
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, obj.position);
        model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1, 0, 0));
        model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0, 1, 0));
        model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0, 0, 1));
        model = glm::scale(model, obj.scale);
        drawGizmo(view, projection, model);
    }

    if (showInterface)
    {
      if (showShortcutHelp) {
          ImGui::SetNextWindowPos(ImVec2(0, 0));
          ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
          ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0.85f));
          ImGui::Begin("HelpOverlay", &showShortcutHelp, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs);
          ImGui::TextColored(ImVec4(1,1,0,1), "KEYBOARD SHORTCUTS");
          ImGui::Separator();
          ImGui::Text("General:\nTAB: Toggle Edit Mode\nESC: Cancel/Exit");
          ImGui::Text("Movement:\nW/A/S/D, SPACE, SHIFT");
          ImGui::Text("Edit:\nG: Move, R: Rotate, S: Scale");
          ImGui::End();
          ImGui::PopStyleColor();
      }

      ImGui::Begin("Scene Objects");
      
      if (ImGui::CollapsingHeader("Import / Spawner", ImGuiTreeNodeFlags_DefaultOpen)) {
          ImGui::Text("Add New Object");
          
          ImGui::InputText("Model Path", importModelPath, 256);
          ImGui::SameLine();
          if (ImGui::Button("...##Model")) {
              std::string path = OpenFileDialog();
              if (!path.empty()) strncpy(importModelPath, path.c_str(), 256);
          }
          
          ImGui::RadioButton("Default Material", &importMode, 0); ImGui::SameLine();
          ImGui::RadioButton("Solid Color", &importMode, 1); ImGui::SameLine();
          ImGui::RadioButton("Custom Texture", &importMode, 2);

          if (importMode == 1) {
              ImGui::ColorEdit3("Color", importSolidColor);
          } else if (importMode == 2) {
              ImGui::InputText("Texture Path", importTexPath, 256);
              ImGui::SameLine();
              if (ImGui::Button("...##Tex")) {
                  std::string path = OpenFileDialog();
                  if (!path.empty()) strncpy(importTexPath, path.c_str(), 256);
              }
          }

          if (ImGui::Button("Spawn Object", ImVec2(-1, 0))) {
              SceneObject newObj;
              newObj.name = "Object_" + std::to_string(sceneObjects.size());
              newObj.modelPath = importModelPath;
              try {
                  newObj.model = getModel(newObj.modelPath);
                  newObj.position = myCamera.getPosition() + (myCamera.getFrontDirection() * 3.0f);
                  newObj.rotation = glm::vec3(0.0f);
                  newObj.scale = glm::vec3(1.0f);
                  
                  if (importMode == 1) {
                      newObj.isSolidColor = true;
                      newObj.solidColor = glm::make_vec3(importSolidColor);
                      newObj.useCustomTexture = false;
                  } else if (importMode == 2) {
                      newObj.customTextureID = loadTextureFromDisk(importTexPath);
                      if (newObj.customTextureID != 0) newObj.useCustomTexture = true;
                  }

                  sceneObjects.push_back(newObj);
                  selectedObjectIndex = sceneObjects.size() - 1;
              } catch (...) {
                  std::cout << "Error loading model: " << importModelPath << std::endl;
              }
          }
          ImGui::Separator();
          if (ImGui::Button("Quick Cube")) { strcpy(importModelPath, "objects/cube/cube.obj"); importMode = 0; }
          ImGui::SameLine();
          if (ImGui::Button("Quick Nanosuit")) { strcpy(importModelPath, "objects/nanosuit/nanosuit.obj"); importMode = 0; }
      }

      ImGui::Separator();
      ImGui::Text("Scene List");
      ImGui::BeginChild("List", ImVec2(0, 200), true);
      for (int i = 0; i < sceneObjects.size(); i++) {
          std::string label = sceneObjects[i].name + "##" + std::to_string(i);
          if (ImGui::Selectable(label.c_str(), selectedObjectIndex == i)) {
              selectedObjectIndex = i;
          }
      }
      ImGui::EndChild();

      if (selectedObjectIndex >= 0 && selectedObjectIndex < sceneObjects.size()) {
        ImGui::Separator();
        ImGui::Text("Properties: %s", sceneObjects[selectedObjectIndex].name.c_str());
        SceneObject& currentObj = sceneObjects[selectedObjectIndex];
        ImGui::DragFloat3("Pos", glm::value_ptr(currentObj.position), 0.1f);
        ImGui::DragFloat3("Rot", glm::value_ptr(currentObj.rotation), 1.0f);
        ImGui::DragFloat3("Scale", glm::value_ptr(currentObj.scale), 0.01f);
        ImGui::Checkbox("Spin", &currentObj.isSpinning);
      }
      ImGui::End();

      ImGui::Begin("Global Settings");
      if (currentMode != MODE_NONE) ImGui::TextColored(ImVec4(1,1,0,1), "TRANSFORMING... (L-Click to Apply)");
      
      if (ImGui::CollapsingHeader("Rendering")) {
          const char* modes[] = {"Solid", "Wireframe", "Points"};
          if (ImGui::Combo("Render Mode", &renderMode, modes, IM_ARRAYSIZE(modes))) updateRenderMode();
          ImGui::Checkbox("Show World Grid", &showGrid);
          ImGui::Checkbox("Enable Fog", &enableFog);
          ImGui::Checkbox("Enable Textures", &useTexture);
          ImGui::Checkbox("Animation Mode", &enableAnimation);
      }
      if (ImGui::CollapsingHeader("Scene File")) {
          ImGui::InputText("Filename", sceneFilenameBuffer, IM_ARRAYSIZE(sceneFilenameBuffer));
          if (ImGui::Button("Save Scene")) saveScene(sceneFilenameBuffer);
          ImGui::SameLine();
          if (ImGui::Button("Load Scene")) loadScene(sceneFilenameBuffer);
      }
      if (ImGui::CollapsingHeader("Lighting & Time", ImGuiTreeNodeFlags_DefaultOpen)) {
          ImGui::Text("Time of Day");
          ImGui::Checkbox("Day/Night Cycle", &enableDayNightCycle);
          ImGui::SliderFloat("Time (Hr)", &timeOfDay, 0.0f, 24.0f);
          ImGui::SliderFloat("Speed", &timeSpeed, 0.0f, 10.0f);
          
          ImGui::Separator();
          ImGui::Text("Directional Light (Sun)");
          ImGui::DragFloat3("Sun Dir", glm::value_ptr(globalLightDir), 0.1f);
          ImGui::ColorEdit3("Sun Color", glm::value_ptr(globalLightColor));
          
          ImGui::Separator();
          ImGui::Text("Point Light (Lamp)");
          ImGui::Checkbox("Rainbow Lamp", &lampRainbow);
          ImGui::DragFloat3("Lamp Pos", glm::value_ptr(pointLightPos), 0.1f);
          ImGui::ColorEdit3("Lamp Color", glm::value_ptr(pointLightColor));
      }
      ImGui::End();

      if (showObjContextMenu) {
          ImGui::OpenPopup("ObjectContextMenu");
          showObjContextMenu = false; 
      }
      if (ImGui::BeginPopup("ObjectContextMenu")) {
          if (selectedObjectIndex >= 0) {
              SceneObject& obj = sceneObjects[selectedObjectIndex];
              ImGui::Text("Action: %s", obj.name.c_str());
              ImGui::Separator();
              if (ImGui::MenuItem("Reset Position")) obj.position = glm::vec3(0.0f);
              if (ImGui::MenuItem("Reset Rotation")) obj.rotation = glm::vec3(0.0f);
              if (ImGui::MenuItem("Reset Scale")) obj.scale = glm::vec3(1.0f);
              ImGui::Separator();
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

// --- FUNCTIONS ---

// Update lighting and fog based on time of day
void updateDayNightCycle() {
    // Convert 0-24h to angle (0 at Noon, 180 at Midnight, 360 at Noon)
    // Actually, let's map: 
    // 6 AM = Sunrise (0 deg), 12 PM = Noon (90 deg), 6 PM = Sunset (180 deg), 12 AM = Midnight (270 deg)
    // 0h = -90 deg
    float angle = (timeOfDay - 6.0f) * 15.0f; // 15 degrees per hour
    float rad = glm::radians(angle);
    
    // Sun rotates around Z axis for East-West movement
    globalLightDir = glm::normalize(glm::vec3(sin(rad), sin(rad), cos(rad))); 
    // Simplified: Rotate in XY plane? No, East is usually +X or +Z.
    // Let's just make it rotate over the scene.
    // 0 deg (6am) -> low X
    // 90 deg (12pm) -> high Y
    // 180 deg (6pm) -> low X
    // 270 deg (12am) -> low Y
    globalLightDir = glm::normalize(glm::vec3(0.2f, sin(rad), cos(rad))); 

    float sunHeight = sin(rad); // -1 to 1

    if (sunHeight > 0.1) {
        // Day
        globalLightColor = glm::vec3(1.0f, 0.95f, 0.9f); // Warm sun
        fogColor = glm::mix(glm::vec3(0.7f, 0.8f, 1.0f), glm::vec3(0.2f, 0.6f, 1.0f), sunHeight);
    } else if (sunHeight > -0.2) {
        // Sunset/Sunrise
        float t = (sunHeight + 0.2f) / 0.3f;
        globalLightColor = glm::mix(glm::vec3(1.0f, 0.4f, 0.2f), glm::vec3(1.0f, 0.95f, 0.9f), t);
        fogColor = glm::mix(glm::vec3(0.8f, 0.3f, 0.1f), glm::vec3(0.7f, 0.8f, 1.0f), t);
    } else {
        // Night
        globalLightColor = glm::vec3(0.05f, 0.05f, 0.15f); // Moonlight
        fogColor = glm::vec3(0.0f, 0.0f, 0.05f);
    }
}

void initSkybox() {
    float skyboxVertices[] = {
        // positions          
        -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f,  1.0f
    };

    glGenVertexArrays(1, &skyboxVAO);
    glGenBuffers(1, &skyboxVBO);
    glBindVertexArray(skyboxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), &skyboxVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
}

void drawSkybox(glm::mat4 view, glm::mat4 projection) {
    glDepthFunc(GL_LEQUAL);  // Change depth function so depth test passes when values are equal to depth buffer's content
    skyboxShader.useShaderProgram();
    
    // Remove translation from view matrix (skybox shouldn't move with camera)
    glm::mat4 viewNoTrans = glm::mat4(glm::mat3(view));
    glUniformMatrix4fv(glGetUniformLocation(skyboxShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(viewNoTrans));
    glUniformMatrix4fv(glGetUniformLocation(skyboxShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    
    // Pass Sun and Time
    glUniform3fv(glGetUniformLocation(skyboxShader.shaderProgram, "sunDir"), 1, glm::value_ptr(globalLightDir));
    glUniform1f(glGetUniformLocation(skyboxShader.shaderProgram, "timeOfDay"), timeOfDay);

    glBindVertexArray(skyboxVAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
    glDepthFunc(GL_LESS); // Set depth function back to default
}

void drawSceneObjects(gps::Shader& shader, bool isShadowPass) {
    glStencilMask(0x00);
    for (int i = 0; i < sceneObjects.size(); i++)
    {
      SceneObject& obj = sceneObjects[i];
      if (obj.isSpinning) obj.rotation.y += 90.0f * deltaTime;
      glm::mat4 model = glm::mat4(1.0f);
      model = glm::translate(model, obj.position);
      model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1, 0, 0));
      model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0, 1, 0));
      model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0, 0, 1));
      model = glm::scale(model, obj.scale);

      glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));

      if (!isShadowPass) {
          glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(myCamera.getViewMatrix() * model));
          glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(normalMatrix));
          glUniform1i(glGetUniformLocation(shader.shaderProgram, "isUnlit"), 0);
          glUniform3fv(glGetUniformLocation(shader.shaderProgram, "objectColor"), 1, glm::value_ptr(glm::vec3(1.0f))); 
          glActiveTexture(GL_TEXTURE0);
          if (obj.isSolidColor) {
              glBindTexture(GL_TEXTURE_2D, defaultTextureId);
              glUniform3fv(glGetUniformLocation(shader.shaderProgram, "objectColor"), 1, glm::value_ptr(obj.solidColor));
          } else if (obj.useCustomTexture) {
              glBindTexture(GL_TEXTURE_2D, obj.customTextureID);
          } else {
              glBindTexture(GL_TEXTURE_2D, defaultTextureId);
          }
      }
      if (!isShadowPass && i == selectedObjectIndex) {
          glStencilFunc(GL_ALWAYS, 1, 0xFF);
          glStencilMask(0xFF);
      } else {
          glStencilMask(0x00);
      }
      glUniform1f(glGetUniformLocation(shader.shaderProgram, "outlineThickness"), 0.0f);
      if (obj.model) obj.model->Draw(shader);
    }
    if (!isShadowPass && selectedObjectIndex != -1 && selectedObjectIndex < sceneObjects.size()) {
        SceneObject& obj = sceneObjects[selectedObjectIndex];
        glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
        glStencilMask(0x00); 
        glDisable(GL_DEPTH_TEST);
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, obj.position);
        model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1, 0, 0));
        model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0, 1, 0));
        model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0, 0, 1));
        model = glm::scale(model, obj.scale * 1.02f); 
        glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(shader.shaderProgram, "isUnlit"), 1);
        glUniform3f(glGetUniformLocation(shader.shaderProgram, "unifiedColor"), 1.0f, 0.6f, 0.0f); 
        if (obj.model) obj.model->Draw(shader);
        glStencilMask(0xFF);
        glStencilFunc(GL_ALWAYS, 0, 0xFF);
        glEnable(GL_DEPTH_TEST);
        glUniform1i(glGetUniformLocation(shader.shaderProgram, "isUnlit"), 0);
    }
}

void selectObjectByRay(GLFWwindow* window, float mouseX, float mouseY) {
    int width, height;
    glfwGetFramebufferSize(window, &width, &height); 
    float x = (2.0f * mouseX) / width - 1.0f;
    float y = 1.0f - (2.0f * mouseY) / height;
    glm::vec4 ray_clip = glm::vec4(x, y, -1.0, 1.0);
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)width / (float)height, 0.1f, 100.0f);
    glm::vec4 ray_eye = glm::inverse(projection) * ray_clip;
    ray_eye = glm::vec4(ray_eye.x, ray_eye.y, -1.0, 0.0);
    glm::vec3 ray_wor = glm::vec3(glm::inverse(myCamera.getViewMatrix()) * ray_eye);
    ray_wor = glm::normalize(ray_wor);
    glm::vec3 ray_origin_world = myCamera.getPosition();
    float closestDist = std::numeric_limits<float>::max();
    int hitIndex = -1;
    for (int i = 0; i < sceneObjects.size(); i++) {
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, sceneObjects[i].position);
        model = glm::rotate(model, glm::radians(sceneObjects[i].rotation.x), glm::vec3(1, 0, 0));
        model = glm::rotate(model, glm::radians(sceneObjects[i].rotation.y), glm::vec3(0, 1, 0));
        model = glm::rotate(model, glm::radians(sceneObjects[i].rotation.z), glm::vec3(0, 0, 1));
        model = glm::scale(model, sceneObjects[i].scale);
        glm::mat4 invModel = glm::inverse(model);
        glm::vec3 ray_origin_model = glm::vec3(invModel * glm::vec4(ray_origin_world, 1.0f));
        glm::vec3 ray_dir_model = glm::normalize(glm::vec3(invModel * glm::vec4(ray_wor, 0.0f)));
        glm::vec3 boxMin(-1.0f), boxMax(1.0f); 
        float tBox;
        if (!rayBoxIntersection(ray_origin_model, ray_dir_model, boxMin, boxMax, tBox)) continue;
        const std::vector<gps::Mesh>& meshes = sceneObjects[i].model->getMeshes();
        for (const auto& mesh : meshes) {
             for (size_t j = 0; j < mesh.indices.size(); j += 3) {
                 glm::vec3 v0 = mesh.vertices[mesh.indices[j]].Position;
                 glm::vec3 v1 = mesh.vertices[mesh.indices[j+1]].Position;
                 glm::vec3 v2 = mesh.vertices[mesh.indices[j+2]].Position;
                 v0 = glm::vec3(model * glm::vec4(v0, 1.0f));
                 v1 = glm::vec3(model * glm::vec4(v1, 1.0f));
                 v2 = glm::vec3(model * glm::vec4(v2, 1.0f));
                 float t = 0.0f;
                 if (rayTriangleIntersection(ray_origin_world, ray_wor, v0, v1, v2, t)) {
                     if (t < closestDist) {
                         closestDist = t;
                         hitIndex = i;
                     }
                 }
             }
        }
    }
    selectedObjectIndex = hitIndex;
}

GLuint loadTextureFromDisk(const char* path) {
    unsigned int textureID;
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
        return textureID;
    } else {
        std::cout << "Texture failed to load at path: " << path << std::endl;
        stbi_image_free(data);
        return 0;
    }
}

void initShadowMap() {
    glGenFramebuffers(1, &depthMapFBO);
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (ImGui::GetIO().WantCaptureMouse) return;
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        if (showInterface) {
            if (currentMode != MODE_NONE) {
                currentMode = MODE_NONE; 
            } else {
                double xpos, ypos;
                glfwGetCursorPos(window, &xpos, &ypos);
                selectObjectByRay(window, (float)xpos, (float)ypos);
            }
        }
    }
    else if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) {
        if (showInterface && selectedObjectIndex != -1) {
            showObjContextMenu = true;
        }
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
    int size = 100; // [FIXED] Increased Grid Size to 100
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
      if (currentMode == MODE_ROTATE) {
          obj.rotation.y += dx * sens * 5.0f;
      }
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