#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>
#include <ctime>

#define GLEW_STATIC
#include <GL/glew.h>
#include <GLFW/glfw3.h>

#pragma warning(push)
#pragma warning(disable: 6262)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#pragma warning(pop)

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;
const int WIN_SCORE = 10;

struct Ball
{
    float x;
    float y;
    float size;
    float speed;
    float radius;
    int points;
    unsigned int texture;
};

enum GameState
{
    PLAYING = 0,
    WIN = 1,
    LOSE = 2
};

float playerX = 0.0f;
const float playerY = -0.78f;
const float playerSize = 0.20f;
const float playerRadius = 0.09f;
const float playerSpeed = 1.35f;

Ball bigBall;
Ball smallBall;
int score = 0;
GameState gameState = PLAYING;
bool spaceWasDown = false;

unsigned int shaderProgram = 0;
unsigned int quadVAO = 0, quadVBO = 0, quadEBO = 0;

unsigned int backgroundTexture = 0;
unsigned int smileTexture = 0;
unsigned int bigBallTexture = 0;
unsigned int smallBallTexture = 0;
unsigned int winTexture = 0;
unsigned int loseTexture = 0;
unsigned int scoreTextures[WIN_SCORE + 1];

int offsetLoc = -1;
int scaleLoc = -1;
int samplerLoc = -1;

const char* vertexShaderSource = "#version 330 core\n"
"layout (location = 0) in vec3 aPos;\n"
"layout (location = 1) in vec2 aTexCoord;\n"
"out vec2 TexCoord;\n"
"uniform vec2 uOffset;\n"
"uniform vec2 uScale;\n"
"void main()\n"
"{\n"
"   vec3 pos = aPos;\n"
"   pos.xy = pos.xy * uScale + uOffset;\n"
"   gl_Position = vec4(pos, 1.0);\n"
"   TexCoord = aTexCoord;\n"
"}\n";

const char* fragmentShaderSource = "#version 330 core\n"
"out vec4 FragColor;\n"
"in vec2 TexCoord;\n"
"uniform sampler2D uTexture;\n"
"void main()\n"
"{\n"
"   FragColor = texture(uTexture, TexCoord);\n"
"}\n";

float randomRange(float minValue, float maxValue)
{
    float t = (float)rand() / (float)RAND_MAX;
    return minValue + (maxValue - minValue) * t;
}

unsigned int compileShader(unsigned int type, const char* source)
{
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    int success = 0;
    char infoLog[1024];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        glGetShaderInfoLog(shader, 1024, NULL, infoLog);
        std::cout << "ERROR::SHADER::COMPILATION_FAILED\n" << infoLog << std::endl;
    }
    return shader;
}

unsigned int createProgram(const char* vertexSrc, const char* fragmentSrc)
{
    unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexSrc);
    unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSrc);

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    int success = 0;
    char infoLog[1024];
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success)
    {
        glGetProgramInfoLog(program, 1024, NULL, infoLog);
        std::cout << "ERROR::PROGRAM::LINKING_FAILED\n" << infoLog << std::endl;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return program;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

unsigned int loadTexture(const char* path)
{
    unsigned int textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width = 0, height = 0, nrChannels = 0;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path, &width, &height, &nrChannels, 0);

    if (data)
    {
        GLenum format = GL_RGB;
        if (nrChannels == 1) format = GL_RED;
        else if (nrChannels == 3) format = GL_RGB;
        else if (nrChannels == 4) format = GL_RGBA;

        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "Loaded image: " << path << std::endl;
    }
    else
    {
        std::cout << "FAILED TO LOAD IMAGE: " << path << std::endl;
    }

    stbi_image_free(data);
    return textureID;
}

void drawImage(float cx, float cy, float w, float h, unsigned int texture)
{
    glUseProgram(shaderProgram);
    glUniform2f(offsetLoc, cx, cy);
    glUniform2f(scaleLoc, w, h);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(samplerLoc, 0);

    glBindVertexArray(quadVAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
}

void respawnBall(Ball& ball, bool isSmall)
{
    if (isSmall)
    {
        ball.size = 0.18f;
        ball.speed = 0.88f;
        ball.radius = 0.078f;
        ball.points = 2;
        ball.texture = smallBallTexture;
    }
    else
    {
        ball.size = 0.31f;
        ball.speed = 0.40f;
        ball.radius = 0.135f;
        ball.points = 1;
        ball.texture = bigBallTexture;
    }

    float xLimit = 0.95f - ball.size * 0.5f;
    ball.x = randomRange(-xLimit, xLimit);
    ball.y = randomRange(1.12f, 1.75f);
}

void resetGame()
{
    score = 0;
    playerX = 0.0f;
    gameState = PLAYING;
    respawnBall(bigBall, false);
    respawnBall(smallBall, true);
    smallBall.y += 0.45f;
    std::cout << "New game. Score: 0/10" << std::endl;
}

bool checkCollision(const Ball& ball)
{
    float dx = ball.x - playerX;
    float dy = ball.y - playerY;
    float dist = std::sqrt(dx * dx + dy * dy);
    return dist <= (ball.radius + playerRadius);
}

void processInput(GLFWwindow* window, float deltaTime)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (gameState == PLAYING)
    {
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            playerX -= playerSpeed * deltaTime;

        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            playerX += playerSpeed * deltaTime;

        float limit = 0.98f - playerSize * 0.5f;
        if (playerX < -limit) playerX = -limit;
        if (playerX > limit)  playerX = limit;
    }
    else
    {
        bool spaceDown = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
        if (spaceDown && !spaceWasDown)
        {
            resetGame();
        }
        spaceWasDown = spaceDown;
    }
}

void updateBall(Ball& ball, bool isSmall, float deltaTime)
{
    ball.y -= ball.speed * deltaTime;

    if (checkCollision(ball))
    {
        gameState = LOSE;
        std::cout << "GAME OVER: the smile touched a ball." << std::endl;
        return;
    }

    if (ball.y < -1.18f)
    {
        score += ball.points;
        if (score > WIN_SCORE) score = WIN_SCORE;
        std::cout << "Score: " << score << "/10" << std::endl;

        if (score >= WIN_SCORE)
        {
            gameState = WIN;
            std::cout << "YOU WIN! Press SPACE to restart." << std::endl;
        }
        else
        {
            respawnBall(ball, isSmall);
        }
    }
}

void updateGame(float deltaTime)
{
    if (gameState != PLAYING)
        return;

    updateBall(bigBall, false, deltaTime);
    if (gameState == PLAYING)
        updateBall(smallBall, true, deltaTime);
}

void drawGame()
{
    drawImage(0.0f, 0.0f, 2.0f, 2.0f, backgroundTexture);

    int safeScore = score;
    if (safeScore < 0) safeScore = 0;
    if (safeScore > WIN_SCORE) safeScore = WIN_SCORE;
    drawImage(-0.62f, 0.86f, 0.72f, 0.15f, scoreTextures[safeScore]);

    drawImage(playerX, playerY, playerSize, playerSize, smileTexture);
    drawImage(bigBall.x, bigBall.y, bigBall.size, bigBall.size, bigBall.texture);
    drawImage(smallBall.x, smallBall.y, smallBall.size, smallBall.size, smallBall.texture);

    if (gameState == WIN)
        drawImage(0.0f, 0.15f, 0.90f, 0.28f, winTexture);
    else if (gameState == LOSE)
        drawImage(0.0f, 0.15f, 1.05f, 0.30f, loseTexture);
}

void printInstructions()
{
    std::cout << "==============================" << std::endl;
    std::cout << "Smile Image Dodge Game" << std::endl;
    std::cout << "LEFT / RIGHT or A / D: move smile" << std::endl;
    std::cout << "Avoid the balls." << std::endl;
    std::cout << "Big slow ball = 1 point" << std::endl;
    std::cout << "Small fast ball = 2 points" << std::endl;
    std::cout << "Win at 10 points" << std::endl;
    std::cout << "Touching any ball = lose" << std::endl;
    std::cout << "SPACE after win/lose = restart" << std::endl;
    std::cout << "ESC = exit" << std::endl;
    std::cout << "==============================" << std::endl;
}

int main()
{
    srand((unsigned int)time(0));
    printInstructions();

    if (!glfwInit())
    {
        std::cout << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Smile Image Dodge Game", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK)
    {
        std::cout << "Failed to initialize GLEW" << std::endl;
        glfwTerminate();
        return -1;
    }

    glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shaderProgram = createProgram(vertexShaderSource, fragmentShaderSource);
    offsetLoc = glGetUniformLocation(shaderProgram, "uOffset");
    scaleLoc = glGetUniformLocation(shaderProgram, "uScale");
    samplerLoc = glGetUniformLocation(shaderProgram, "uTexture");

    float quadVertices[] = {
        // positions           // texture coords
        -0.5f, -0.5f, 0.0f,    0.0f, 0.0f,
         0.5f, -0.5f, 0.0f,    1.0f, 0.0f,
         0.5f,  0.5f, 0.0f,    1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f,    0.0f, 1.0f
    };

    unsigned int quadIndices[] = { 0, 1, 2, 2, 3, 0 };

    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glGenBuffers(1, &quadEBO);

    glBindVertexArray(quadVAO);

    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(quadIndices), quadIndices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    backgroundTexture = loadTexture("background.jpg");
    smileTexture = loadTexture("awesomeface1.png");
    bigBallTexture = loadTexture("bigBall.png");
    smallBallTexture = loadTexture("smallBall.png");
    winTexture = loadTexture("win.png");
    loseTexture = loadTexture("lose.png");

    for (int i = 0; i <= WIN_SCORE; i++)
    {
        std::string path = "score_" + std::to_string(i) + ".png";
        scoreTextures[i] = loadTexture(path.c_str());
    }

    resetGame();

    float lastFrame = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = (float)glfwGetTime();
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window, deltaTime);
        updateGame(deltaTime);

        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        drawGame();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteBuffers(1, &quadEBO);
    glDeleteProgram(shaderProgram);

    glDeleteTextures(1, &backgroundTexture);
    glDeleteTextures(1, &smileTexture);
    glDeleteTextures(1, &bigBallTexture);
    glDeleteTextures(1, &smallBallTexture);
    glDeleteTextures(1, &winTexture);
    glDeleteTextures(1, &loseTexture);
    glDeleteTextures(WIN_SCORE + 1, scoreTextures);

    glfwTerminate();
    return 0;
}
