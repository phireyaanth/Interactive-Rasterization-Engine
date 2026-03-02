#ifndef APP_H
#define APP_H

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "app/Window.h"
#include "shape/Pixel.h"


class Shader;
class Renderable;


class App : private Window
{
public:
    static App & getInstance();

    void run();

private:
    // GLFW callbacks.
    static void cursorPosCallback(GLFWwindow *, double, double);
    static void framebufferSizeCallback(GLFWwindow *, int, int);
    static void keyCallback(GLFWwindow *, int, int, int, int);
    static void mouseButtonCallback(GLFWwindow *, int, int, int);
    static void scrollCallback(GLFWwindow *, double, double);

    static void perFrameTimeLogic(GLFWwindow *);
    static void processKeyInput(GLFWwindow *);

    // from CMakeLists.txt, compile definition
    static constexpr char kWindowName[] {WINDOW_NAME};
    static constexpr int kWindowWidth {1000};
    static constexpr int kWindowHeight {1000};

private:
    /// Bresenham line-drawing algorithm for line (x0, y0) -> (x1, y1) in screen space,
    /// given that its slope m satisfies 0.0 <= m <= 1.0 and that (x0, y0) is the start position.
    /// All pixels on this line are appended to path.
    static void bresenhamLine(std::vector<Pixel::Vertex> & path, int x0, int y0, int x1, int y1);
    static void midpointLine(std::vector<Pixel::Vertex>& path, int x0, int y0, int x1, int y1);
    App();

    void render();

    // Shaders.
    // In principle, a shader could be reused across multiple objects.
    // Thus, these shaders are not designed as members of object classes.
    std::unique_ptr<Shader> pPixelShader {nullptr};

    // Objects to render.
    std::vector<std::unique_ptr<Renderable>> shapes;

    // Object attributes affected by GUI.
    bool animationEnabled {true};
    bool showPreview {false};

    // Frontend GUI
    double timeElapsedSinceLastFrame {0.0};
    double lastFrameTimeStamp {0.0};

    bool mousePressed {false};
    glm::dvec2 mousePos {0.0, 0.0};

    // Note lastMouseLeftClickPos is different from lastMouseLeftPressPos.
    // If you press left button (and hold it there) and move the mouse,
    // lastMouseLeftPressPos gets updated to the current mouse position
    // (while lastMouseLeftClickPos, if there is one, remains the original value).
    glm::dvec2 lastMouseLeftClickPos {0.0, 0.0};
    glm::dvec2 lastMouseLeftPressPos {0.0, 0.0};

    //MODE UI
    // --- HW1 modes ---
    enum class Mode { Line, Poly, CircleEllipse };
    Mode mode { Mode::Line };              // start in Mode 1 by default

    // Key holds (tracked in keyCallback)
    bool cHeld { false };
    bool shiftHeld { false };

    // Part 3: poly-line / polygon state
    bool polyInProgress { false };
    std::vector<glm::ivec2> polyVerts;

    // Part 4: circle / ellipse state
    bool centerSet { false };
    glm::ivec2 center { 0, 0 };

    // Mode helpers
    void setMode(Mode m);
    void clearCanvas();                    // clears Pixel::path and sets dirty

    // Raster helpers
    static void appendLine(std::vector<Pixel::Vertex>& out, int x0, int y0, int x1, int y1);

    // Part 4 rasterization (midpoint)
    static void midpointCircle(std::vector<Pixel::Vertex>& out, int xc, int yc, int r);
    static void midpointEllipse(std::vector<Pixel::Vertex>& out, int xc, int yc, int a, int b);
};


#endif  // APP_H
