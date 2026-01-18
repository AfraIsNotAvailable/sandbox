#include <glad/glad.h>

#include "Camera.hpp"
#include "Model3D.hpp"
#include "Shader.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <GLFW/glfw3.h>
#include <iostream>
#include <string>
#include <vector>

// --- Function Prototypes ---
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouseCallback(GLFWwindow* window, double xpos, double ypos);
void processInput(GLFWwindow* window);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void updateRenderMode();

// --- Settings & Globals ---
const unsigned int SCR_WIDTH = 1024;
const unsigned int SCR_HEIGHT = 768;

// Camera
gps::Camera myCamera(glm::vec3(0.0f, 2.0f, 5.5f), glm::vec3(0.0f, 0.0f, 0.0f),
                     glm::vec3(0.0f, 1.0f, 0.0f));

float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool  firstMouse = true;
float yaw = -90.0f;
float pitch = 0.0f;

// State Variables
bool cursorLocked = true;
bool showInterface = false;
int  renderMode = 0;

// Timing
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Resources
gps::Model3D nanosuitModel;
gps::Model3D cubeModel;
gps::Shader  myCustomShader;

struct SceneObject
{
  std::string   name;
  gps::Model3D* model;
  glm::vec3     position;
  glm::vec3     rotation;
  glm::vec3     scale;
  glm::vec3     color;
};

std::vector<SceneObject> sceneObjects;
int                      selectedObjectIndex = 0;

int main()
{
  // 1. Initialize GLFW
  glfwInit();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

  GLFWwindow* window =
      glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Horror Engine Interface", NULL, NULL);
  if (window == NULL)
  {
    std::cout << "Failed to create GLFW window" << std::endl;
    glfwTerminate();
    return -1;
  }
  glfwMakeContextCurrent(window);

  glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
  glfwSetCursorPosCallback(window, mouseCallback);
  glfwSetKeyCallback(window, key_callback);

  glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

  if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
  {
    std::cout << "Failed to initialize GLAD" << std::endl;
    return -1;
  }

  glEnable(GL_DEPTH_TEST);

  // 2. Initialize ImGui
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  (void)io;
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 410");

  // 3. Load Resources
  try
  {
    myCustomShader.loadShader("shaders/shaderStart.vert", "shaders/shaderStart.frag");
    nanosuitModel.LoadModel("objects/nanosuit/nanosuit.obj");
    cubeModel.LoadModel("objects/cube/cube.obj");
  }
  catch (...)
  {
    std::cout << "Failed to load resources." << std::endl;
  }

  SceneObject startObj;
  startObj.name = "Nanosuit 1";
  startObj.model = &nanosuitModel;
  startObj.position = glm::vec3(0.0f, 0.0f, 0.0f);
  startObj.rotation = glm::vec3(0.0f);
  startObj.scale = glm::vec3(1.0f);
  startObj.color = glm::vec3(1.0f);
  sceneObjects.push_back(startObj);

  // 4. Render Loop
  while (!glfwWindowShouldClose(window))
  {
    float currentFrame = glfwGetTime();
    deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;

    processInput(window);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    myCustomShader.useShaderProgram();

    glm::mat4 view = myCamera.getViewMatrix();
    glm::mat4 projection =
        glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);

    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "view"), 1, GL_FALSE,
                       glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "projection"), 1,
                       GL_FALSE, glm::value_ptr(projection));

    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "lightDir"), 0.5f, 1.0f, 0.5f);
    glUniform3f(glGetUniformLocation(myCustomShader.shaderProgram, "lightColor"), 1.0f, 1.0f, 1.0f);

    for (const auto& obj : sceneObjects)
    {
      glm::mat4 model = glm::mat4(1.0f);
      model = glm::translate(model, obj.position);
      model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1, 0, 0));
      model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0, 1, 0));
      model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0, 0, 1));
      model = glm::scale(model, obj.scale);

      glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "model"), 1, GL_FALSE,
                         glm::value_ptr(model));

      glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
      glUniformMatrix3fv(glGetUniformLocation(myCustomShader.shaderProgram, "normalMatrix"), 1,
                         GL_FALSE, glm::value_ptr(normalMatrix));

      glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "baseColor"), 1,
                   glm::value_ptr(obj.color));

      if (obj.model)
        obj.model->Draw(myCustomShader);
    }

    if (showInterface)
    {
      ImGui::Begin("Control Panel");
      ImGui::Text("Press TAB to resume flying");
      ImGui::Separator();

      const char* modes[] = {"Solid", "Wireframe", "Points"};
      if (ImGui::Combo("Viewing Mode", &renderMode, modes, IM_ARRAYSIZE(modes)))
      {
        updateRenderMode();
      }

      ImGui::Separator();
      ImGui::Text("Spawner:");

      // --- UPDATED: Use Public Getters ---
      if (ImGui::Button("Add Nanosuit"))
      {
        SceneObject newObj;
        newObj.name = "Suit " + std::to_string(sceneObjects.size());
        newObj.model = &nanosuitModel;
        // Using .getPosition() and .getFrontDirection() now!
        newObj.position = myCamera.getPosition() + (myCamera.getFrontDirection() * 3.0f);
        newObj.rotation = glm::vec3(0.0f);
        newObj.scale = glm::vec3(1.0f);
        newObj.color = glm::vec3(1.0f);
        sceneObjects.push_back(newObj);
        selectedObjectIndex = sceneObjects.size() - 1;
      }
      ImGui::SameLine();
      if (ImGui::Button("Add Cube"))
      {
        SceneObject newObj;
        newObj.name = "Cube " + std::to_string(sceneObjects.size());
        newObj.model = &cubeModel;
        newObj.position = myCamera.getPosition() + (myCamera.getFrontDirection() * 3.0f);
        newObj.rotation = glm::vec3(0.0f);
        newObj.scale = glm::vec3(1.0f);
        newObj.color = glm::vec3(1.0f, 0.0f, 0.0f);
        sceneObjects.push_back(newObj);
        selectedObjectIndex = sceneObjects.size() - 1;
      }
      // -----------------------------------

      ImGui::Separator();
      if (!sceneObjects.empty())
      {
        if (ImGui::BeginCombo("Select Object", sceneObjects[selectedObjectIndex].name.c_str()))
        {
          for (int i = 0; i < sceneObjects.size(); i++)
          {
            bool isSelected = (selectedObjectIndex == i);
            if (ImGui::Selectable(sceneObjects[i].name.c_str(), isSelected))
            {
              selectedObjectIndex = i;
            }
            if (isSelected)
              ImGui::SetItemDefaultFocus();
          }
          ImGui::EndCombo();
        }
        SceneObject& currentObj = sceneObjects[selectedObjectIndex];
        ImGui::DragFloat3("Position", glm::value_ptr(currentObj.position), 0.1f);
        ImGui::DragFloat3("Rotation", glm::value_ptr(currentObj.rotation), 1.0f);
        ImGui::DragFloat3("Scale", glm::value_ptr(currentObj.scale), 0.1f);
        ImGui::ColorEdit3("Color", glm::value_ptr(currentObj.color));
      }
      ImGui::End();
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);
    glfwPollEvents();
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwTerminate();
  return 0;
}

void updateRenderMode()
{
  switch (renderMode)
  {
  case 0:
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    break;
  case 1:
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    break;
  case 2:
    glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
    break;
  }
}

void processInput(GLFWwindow* window)
{
  if (cursorLocked)
  {
    float speed = 5.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
      myCamera.move(gps::MOVE_FORWARD, speed);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
      myCamera.move(gps::MOVE_BACKWARD, speed);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
      myCamera.move(gps::MOVE_LEFT, speed);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
      myCamera.move(gps::MOVE_RIGHT, speed);
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
      myCamera.move(gps::MOVE_UP, speed);
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
      myCamera.move(gps::MOVE_DOWN, speed);
  }
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
  if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
    glfwSetWindowShouldClose(window, true);
  if (key == GLFW_KEY_TAB && action == GLFW_PRESS)
  {
    cursorLocked = !cursorLocked;
    showInterface = !cursorLocked;
    if (cursorLocked)
    {
      glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
      firstMouse = true;
    }
    else
    {
      glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
  }
  if (key == GLFW_KEY_M && action == GLFW_PRESS)
  {
    renderMode = (renderMode + 1) % 3;
    updateRenderMode();
  }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
  if (!cursorLocked)
    return;
  if (firstMouse)
  {
    lastX = xpos;
    lastY = ypos;
    firstMouse = false;
  }
  float xoffset = xpos - lastX;
  float yoffset = lastY - ypos;
  lastX = xpos;
  lastY = ypos;
  float sensitivity = 0.1f;
  xoffset *= sensitivity;
  yoffset *= sensitivity;
  yaw += xoffset;
  pitch += yoffset;
  if (pitch > 89.0f)
    pitch = 89.0f;
  if (pitch < -89.0f)
    pitch = -89.0f;
  myCamera.rotate(pitch, yaw);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
  glViewport(0, 0, width, height);
}