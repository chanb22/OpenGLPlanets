#include <iostream>
#include <stdio.h>

#include "SDL.h"
#include <GL/glew.h>

#include "glwindow.h"
#include "geometry.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

using namespace std;

float rotationDegreesEarth = 0.0f;
float rotationDegreesMoon = 0.0f;
float rotationDegreesIncrementAmountEarth = 1.0f;
float rotationDegreesIncrementAmountMoon = 3.0f;
bool isPaused = false;

const char* glGetErrorString(GLenum error)
{
    switch(error)
    {
    case GL_NO_ERROR:
        return "GL_NO_ERROR";
    case GL_INVALID_ENUM:
        return "GL_INVALID_ENUM";
    case GL_INVALID_VALUE:
        return "GL_INVALID_VALUE";
    case GL_INVALID_OPERATION:
        return "GL_INVALID_OPERATION";
    case GL_INVALID_FRAMEBUFFER_OPERATION:
        return "GL_INVALID_FRAMEBUFFER_OPERATION";
    case GL_OUT_OF_MEMORY:
        return "GL_OUT_OF_MEMORY";
    default:
        return "UNRECOGNIZED";
    }
}

void glPrintError(const char* label="Unlabelled Error Checkpoint", bool alwaysPrint=false)
{
    GLenum error = glGetError();
    if(alwaysPrint || (error != GL_NO_ERROR))
    {
        printf("%s: OpenGL error flag is %s\n", label, glGetErrorString(error));
    }
}

GLuint loadShader(const char* shaderFilename, GLenum shaderType)
{
    FILE* shaderFile = fopen(shaderFilename, "r");
    if(!shaderFile)
    {
        return 0;
    }

    fseek(shaderFile, 0, SEEK_END);
    long shaderSize = ftell(shaderFile);
    fseek(shaderFile, 0, SEEK_SET);

    char* shaderText = new char[shaderSize+1];
    size_t readCount = fread(shaderText, 1, shaderSize, shaderFile);
    shaderText[readCount] = '\0';
    fclose(shaderFile);

    GLuint shader = glCreateShader(shaderType);
    glShaderSource(shader, 1, (const char**)&shaderText, NULL);
    glCompileShader(shader);

    delete[] shaderText;

    return shader;
}

GLuint loadShaderProgram(const char* vertShaderFilename,
                       const char* fragShaderFilename)
{
    GLuint vertShader = loadShader(vertShaderFilename, GL_VERTEX_SHADER);
    GLuint fragShader = loadShader(fragShaderFilename, GL_FRAGMENT_SHADER);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertShader);
    glAttachShader(program, fragShader);
    glLinkProgram(program);
    glDeleteShader(vertShader);
    glDeleteShader(fragShader);

    GLint linkStatus;
    glGetProgramiv(program, GL_LINK_STATUS, &linkStatus);
    if(linkStatus != GL_TRUE)
    {
        GLsizei logLength = 0;
        GLchar message[1024];
        glGetProgramInfoLog(program, 1024, &logLength, message);
        cout << "Shader load error: " << message << endl;
        return 0;
    }

    return program;
}

OpenGLWindow::OpenGLWindow()
{
}


void OpenGLWindow::initGL()
{
    // We need to first specify what type of OpenGL context we need before we can create the window
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    sdlWin = SDL_CreateWindow("OpenGL Prac 1",
                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              640, 640, SDL_WINDOW_OPENGL); // set window size to 640x640 - should fit on basically any contemporary display
    if(!sdlWin)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Error", "Unable to create window", 0);
    }
    SDL_GLContext glc = SDL_GL_CreateContext(sdlWin);
    SDL_GL_MakeCurrent(sdlWin, glc);
    SDL_GL_SetSwapInterval(1);

    glewExperimental = true;
    GLenum glewInitResult = glewInit();
    glGetError(); // Consume the error erroneously set by glewInit()
    if(glewInitResult != GLEW_OK)
    {
        const GLubyte* errorString = glewGetErrorString(glewInitResult);
        cout << "Unable to initialize glew: " << errorString;
    }

    int glMajorVersion;
    int glMinorVersion;
    glGetIntegerv(GL_MAJOR_VERSION, &glMajorVersion);
    glGetIntegerv(GL_MINOR_VERSION, &glMinorVersion);
    cout << "Loaded OpenGL " << glMajorVersion << "." << glMinorVersion << " with:" << endl;
    cout << "\tVendor: " << glGetString(GL_VENDOR) << endl;
    cout << "\tRenderer: " << glGetString(GL_RENDERER) << endl;
    cout << "\tVersion: " << glGetString(GL_VERSION) << endl;
    cout << "\tGLSL Version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << endl;

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glClearColor(0.0f,0.0f,0.0f,1); // set background to black

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    // Note that this path is relative to your working directory
    // when running the program (IE if you run from within build
    // then you need to place these files in build as well)
    shader = loadShaderProgram("sphere.vert", "simple.frag"); // sphere.vert handles transformations for spheres
    glUseProgram(shader);

    int colorLoc = glGetUniformLocation(shader, "objectColor");
    glUniform3f(colorLoc, 1.0f, 1.0f, 1.0f); // default object color is white

    // use GeometryData to load sphere object from OBJ file
    GeometryData geometryData;
    geometryData.loadFromOBJFile("sphere.obj");

    int vertexLoc = glGetAttribLocation(shader, "position");
    float vertices[9] = { 0.0f,  0.8f, 0.0f,
                         -0.8f, -0.8f, 0.0f,
                          0.8f, -0.8f, 0.0f };

    glGenBuffers(1, &vertexBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    //glBufferData(GL_ARRAY_BUFFER, 9*sizeof(float), vertices, GL_STATIC_DRAW);

    // load buffer data - only need to do this once here
    glBufferData(GL_ARRAY_BUFFER, geometryData.vertexCount() * 3 * sizeof(float), geometryData.vertexData(), GL_STATIC_DRAW);
    glVertexAttribPointer(vertexLoc, 3, GL_FLOAT, false, 0, 0);
    glEnableVertexAttribArray(vertexLoc);

    glPrintError("Setup complete", true);
}

void OpenGLWindow::render()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    // reset rotationDegrees to the increment amount (so that it smoothly starts on next time step) once it loops around
    if (rotationDegreesEarth >= 360.0f) { rotationDegreesEarth = rotationDegreesIncrementAmountEarth; }
    if (rotationDegreesMoon >= 360.0f) { rotationDegreesMoon = rotationDegreesIncrementAmountMoon; }

    if (!isPaused) { // only increment if we aren't paused
        // rotate by certain amount, allows for speed control
        rotationDegreesEarth += rotationDegreesIncrementAmountEarth;
        rotationDegreesMoon += rotationDegreesIncrementAmountMoon;
    }

    // scale matrix for sun, centered and not rotating so no need for translation or rotation
    glm::mat4 transformSun = glm::scale(glm::mat4(1.0f), glm::vec3(0.25f));

    // earth rotates around the sun
    glm::mat4 transformEarth = transformSun; // use transformation of sun as base
    transformEarth = glm::rotate(glm::mat4(1.0f), glm::radians(rotationDegreesEarth), glm::vec3(0.0f, 0.0f, 1.0f)); // rotate first so that we use the sun as the origin
    transformEarth = glm::translate(transformEarth, glm::vec3(0.6f, 0.0f, 0.0f)); // then translate out/away from the sun
    transformEarth = glm::scale(transformEarth, glm::vec3(0.12f)); // finally reduce the size

    // moon rotates around the earth
    glm::mat4 transformMoon = transformEarth; // use transformation of earth as base
    transformMoon = glm::rotate(transformMoon, glm::radians(rotationDegreesMoon), glm::vec3(0.0f, 0.0f, 1.0f)); // rotate first so that we use the earth as the origin
    transformMoon = glm::translate(transformMoon, glm::vec3(1.7f, 0.0f, 0.0f)); // then translate out/away from the earth
    transformMoon = glm::scale(transformMoon, glm::vec3(0.25f)); // finally reduce the size

    // get locations of uniforms in the vertex shader so we can update them
    int transformLoc = glGetUniformLocation(shader, "transform");
    int colorLoc = glGetUniformLocation(shader, "objectColor");
    
    // set the transformation and color uniforms for the sun
    glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(transformSun));
    glUniform3f(colorLoc, 1.0f, 1.0f, 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, 9216); // draw the sun

    // set the transformation and color uniforms for the earth
    glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(transformEarth));
    glUniform3f(colorLoc, 0.2f, 0.2f, 1.0f);
    glDrawArrays(GL_TRIANGLES, 0, 9216); // draw the earth

    // set the transformation and color uniforms for the moon
    glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(transformMoon));
    glUniform3f(colorLoc, 0.7f, 0.7f, 0.7f);
    glDrawArrays(GL_TRIANGLES, 0, 9216); // draw the moon

//    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Swap the front and back buffers on the window, effectively putting what we just "drew"
    // onto the screen (whereas previously it only existed in memory)
    SDL_GL_SwapWindow(sdlWin); // finally, flip the buffers now that we've drawn all the spheres
}

// The program will exit if this function returns false
bool OpenGLWindow::handleEvent(SDL_Event e)
{
    // A list of keycode constants is available here: https://wiki.libsdl.org/SDL_Keycode
    // Note that SDL provides both Scancodes (which correspond to physical positions on the keyboard)
    // and Keycodes (which correspond to symbols on the keyboard, and might differ across layouts)
    if(e.type == SDL_KEYDOWN)
    {
        if(e.key.keysym.sym == SDLK_ESCAPE)
        {
            return false;
        }

        switch(e.key.keysym.sym) {
            case SDLK_SPACE: // pause or unpause
                if (isPaused) { isPaused = false; } else { isPaused = true; }
                break;
            case SDLK_z: // slow down earth
                if (rotationDegreesIncrementAmountEarth >= 0.5f) { rotationDegreesIncrementAmountEarth *= 0.8f; }
                break;
            case SDLK_a: // speed up earth
                if (rotationDegreesIncrementAmountEarth <= 20.0f) { rotationDegreesIncrementAmountEarth *= 1.2f; }
                break;
            case SDLK_x: // slow down moon
                if (rotationDegreesIncrementAmountMoon >= 0.5f) { rotationDegreesIncrementAmountMoon *= 0.8f; }
                break;
            case SDLK_s: // speed up moon
                if (rotationDegreesIncrementAmountMoon <= 20.0f) { rotationDegreesIncrementAmountMoon *= 1.2f; }
                break;
        }
    }
    return true;
}

void OpenGLWindow::cleanup()
{
    glDeleteBuffers(1, &vertexBuffer);
    glDeleteVertexArrays(1, &vao);
    SDL_DestroyWindow(sdlWin);
}
