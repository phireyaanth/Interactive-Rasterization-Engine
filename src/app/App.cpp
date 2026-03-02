#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <algorithm>

#include "app/App.h"
#include "shape/Pixel.h"
#include "util/Shader.h"



App & App::getInstance()
{
    static App instance;
    return instance;
}


void App::run()
{
    while (!glfwWindowShouldClose(pWindow))
    {
        // Per-frame logic
        perFrameTimeLogic(pWindow);
        processKeyInput(pWindow);

        // Send render commands to OpenGL server
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        render();

        // Check and call events and swap the buffers
        glfwSwapBuffers(pWindow);
        glfwPollEvents();
    }
}


void App::cursorPosCallback(GLFWwindow * window, double xpos, double ypos)
{
    App & app = *reinterpret_cast<App *>(glfwGetWindowUserPointer(window));

    app.mousePos.x = xpos;
    app.mousePos.y = App::kWindowHeight - ypos;

    // only keep this behavior for line mode (optional)
    if (app.mode == Mode::Line && app.mousePressed)
    {
        app.lastMouseLeftPressPos = app.mousePos;
    }

    auto pixel = dynamic_cast<Pixel *>(app.shapes.front().get());
    if (!pixel) return;

    //lines
    if (app.mode == Mode::Line)
    {
        if (app.showPreview)
        {
            int x0 = (int)app.lastMouseLeftPressPos.x;
            int y0 = (int)app.lastMouseLeftPressPos.y;
            int x1 = (int)app.mousePos.x;
            int y1 = (int)app.mousePos.y;

            pixel->path.clear();
            bresenhamLine(pixel->path, x0, y0, x1, y1);
            pixel->dirty = true;
        }
        return;
    }

    // poly
    if (app.mode == Mode::Poly)
    {
        if (app.polyInProgress && !app.polyVerts.empty())
        {
            int mx = (int)app.mousePos.x;
            int my = (int)app.mousePos.y;

            pixel->path.clear();

            // draw all fixed edges
            for (size_t i = 1; i < app.polyVerts.size(); ++i)
            {
                auto a = app.polyVerts[i - 1];
                auto b = app.polyVerts[i];
                appendLine(pixel->path, a.x, a.y, b.x, b.y);
            }

            auto last = app.polyVerts.back();
            appendLine(pixel->path, last.x, last.y, mx, my);

            // if user is holding C, also preview closure: mouse -> first
            if (app.cHeld && app.polyVerts.size() >= 2)
            {
                auto first = app.polyVerts.front();
                appendLine(pixel->path, mx, my, first.x, first.y);
            }


            pixel->dirty = true;
        }
        return;
    }

    // -circle
    if (app.mode == Mode::CircleEllipse)
    {
        if (app.centerSet)
        {
            int xc = app.center.x;
            int yc = app.center.y;
            int mx = (int)app.mousePos.x;
            int my = (int)app.mousePos.y;

            pixel->path.clear();

            if (app.shiftHeld)
            {
                // circle radius 
                int dx = mx - xc;
                int dy = my - yc;
                int r = (int)std::lround(std::sqrt((double)dx * dx + (double)dy * dy));
                midpointCircle(pixel->path, xc, yc, r);
            }
            else
            {
                // ellipse 
                int a = std::abs(mx - xc);
                int b = std::abs(my - yc);
                midpointEllipse(pixel->path, xc, yc, a, b);
            }

            pixel->dirty = true;
        }
        return;
    }
}


void App::framebufferSizeCallback(GLFWwindow * window, int width, int height)
{
    glViewport(0, 0, width, height);
}


void App::keyCallback(GLFWwindow * window, int key, int scancode, int action, int mods)
{
    App & app = *reinterpret_cast<App *>(glfwGetWindowUserPointer(window));

    if (key == GLFW_KEY_C) {
        app.cHeld = (action != GLFW_RELEASE);
    }
    if (key == GLFW_KEY_LEFT_SHIFT || key == GLFW_KEY_RIGHT_SHIFT) {
        app.shiftHeld = (action != GLFW_RELEASE);
    }

    // mode  on press
    if (action == GLFW_PRESS)
    {
        if (key == GLFW_KEY_1) app.setMode(Mode::Line);
        if (key == GLFW_KEY_3) app.setMode(Mode::Poly);
        if (key == GLFW_KEY_4) app.setMode(Mode::CircleEllipse);
    }

    // keep template behavior
    if (key == GLFW_KEY_A && action == GLFW_RELEASE)
    {
        app.animationEnabled = !app.animationEnabled;
    }
}


void App::mouseButtonCallback(GLFWwindow * window, int button, int action, int mods)
{
    App & app = *reinterpret_cast<App *>(glfwGetWindowUserPointer(window));

    auto pixel = dynamic_cast<Pixel *>(app.shapes.front().get());
    if (!pixel) return;

    // line
    if (app.mode == Mode::Line)
    {
        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            if (action == GLFW_PRESS)
            {
                app.mousePressed = true;
                app.lastMouseLeftClickPos = app.mousePos;
                app.lastMouseLeftPressPos = app.mousePos;
            }
            else if (action == GLFW_RELEASE)
            {
                app.mousePressed = false;
                app.showPreview = true;
            }
        }

        if (button == GLFW_MOUSE_BUTTON_RIGHT)
        {
            if (action == GLFW_RELEASE)
            {
                app.showPreview = false;
            }
        }

        return;
    }

    // polygon
    if (app.mode == Mode::Poly)
    {
        if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE)
        {
            int x = (int)app.mousePos.x;
            int y = (int)app.mousePos.y;

            // start a new poly if not in progress
            if (!app.polyInProgress)
            {
                app.polyVerts.clear();
                pixel->path.clear();
                pixel->dirty = true;
                app.polyInProgress = true;
            }

            app.polyVerts.push_back(glm::ivec2{x, y});
            return;
        }

        // right click finalizes
        if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_RELEASE)
        {
            if (!app.polyInProgress || app.polyVerts.empty())
                return;

            int x = (int)app.mousePos.x;
            int y = (int)app.mousePos.y;
            app.polyVerts.push_back(glm::ivec2{x, y});

            pixel->path.clear();

            // draw all edges
            for (size_t i = 1; i < app.polyVerts.size(); ++i)
            {
                auto a = app.polyVerts[i - 1];
                auto b = app.polyVerts[i];
                appendLine(pixel->path, a.x, a.y, b.x, b.y);
            }

            auto first = app.polyVerts.front();
            auto last  = app.polyVerts.back();

           
            if (app.cHeld && app.polyVerts.size() >= 3)
            {
                auto last = app.polyVerts.back();
                auto first = app.polyVerts.front();
                appendLine(pixel->path, last.x, last.y, first.x, first.y);
            }

            pixel->dirty = true;
            app.polyInProgress = false;
            return;
        }

        return;
    }

    // Circle 
    if (app.mode == Mode::CircleEllipse)
    {
        // left click sets center
        if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE)
        {
            app.center = glm::ivec2{ (int)app.mousePos.x, (int)app.mousePos.y };
            app.centerSet = true;
            return;
        }

        // right click finalizes using current mouse as parameter point
        if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_RELEASE)
        {
            if (!app.centerSet) return;

            int xc = app.center.x;
            int yc = app.center.y;
            int x = (int)app.mousePos.x;
            int y = (int)app.mousePos.y;

            pixel->path.clear();

            bool useCircle = app.shiftHeld || ((mods & GLFW_MOD_SHIFT) != 0);

            if (useCircle)
            {
                int dx = x - xc;
                int dy = y - yc;
                int r = (int)std::lround(std::sqrt((double)dx * dx + (double)dy * dy));
                midpointCircle(pixel->path, xc, yc, r);
            }
            else
            {
                int a = std::abs(x - xc);
                int b = std::abs(y - yc);
                midpointEllipse(pixel->path, xc, yc, a, b);
            }

            pixel->dirty = true;
            app.centerSet = false;
            return;
        }

        return;
    }
}


void App::scrollCallback(GLFWwindow * window, double xoffset, double yoffset)
{

}


void App::perFrameTimeLogic(GLFWwindow * window)
{
    App & app = *reinterpret_cast<App *>(glfwGetWindowUserPointer(window));

    double currentFrame = glfwGetTime();
    app.timeElapsedSinceLastFrame = currentFrame - app.lastFrameTimeStamp;
    app.lastFrameTimeStamp = currentFrame;
}


void App::processKeyInput(GLFWwindow * window)
{

}


void App::bresenhamLine(std::vector<Pixel::Vertex> & path, int x0, int y0, int x1, int y1)
{
   //fprintf(stderr, "IN bresenhamLine\n");
    midpointLine(path, x0, y0, x1, y1);
    /*
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int p = 2 * dy - dx;
    int twoDy = 2 * dy;
    int twoDyMinusDx = 2 * (dy - dx);

    int x = x0;
    int y = y0;

    path.emplace_back(x, y, 1.0f, 1.0f, 1.0f);

    while (x < x1)
    {
        ++x;

        if (p < 0)
        {
            p += twoDy;
        }
        else
        {
            ++y;
            p += twoDyMinusDxS;
        }

        path.emplace_back(x, y, 1.0f, 1.0f, 1.0f);
    }
    */
}

void App::midpointLine(std::vector<Pixel::Vertex>& path,
                              int x0, int y0, int x1, int y1)
{
    auto emit = [&](int x, int y) {
        path.emplace_back(x, y, 1.f, 1.f, 1.f);
    };

    int dx = x1 - x0;
    int dy = y1 - y0;

    int sx = (dx >= 0) ? 1 : -1;
    int sy = (dy >= 0) ? 1 : -1;

    int adx = std::abs(dx);
    int ady = std::abs(dy);

    int x = x0, y = y0;
    emit(x, y);

    if (adx == 0) {
        for (int i = 0; i < ady; ++i) {
            y += sy;
            emit(x, y);
        }
        return;
    }

    // SHALLOW
    if (ady <= adx)
    {
        int p = 2 * ady - adx;

        for (int i = 0; i < adx; ++i)
        {
            x += sx;

            if (p < 0)
            {
                // Choose E
                p += 2 * ady;
            }
            else
            {
                // Choose NE 
                y += sy;
                p += 2 * (ady - adx);
            }

            emit(x, y);
        }
    }
    // STEEP
    else
    {
        // Decision variable for (N/S) vs diag
        int p = 2 * adx - ady;

        for (int i = 0; i < ady; ++i)
        {
            // Always step N (sy=+1) or S (sy=-1)
            y += sy;

            if (p < 0)
            {
                // Choose N/S
                p += 2 * adx;
            }
            else
            {
                // Choose NE 
                x += sx;
                p += 2 * (adx - ady);
            }

            emit(x, y);
        }
    }
}

void App::clearCanvas()
{
    if (!shapes.empty())
    {
        auto pixel = dynamic_cast<Pixel *>(shapes.front().get());
        if (pixel)
        {
            pixel->path.clear();
            pixel->dirty = true;
        }
    }
}

void App::setMode(Mode m)
{
    mode = m;

    if (mode == Mode::Line) {
        fprintf(stderr, "in mode 1\n");
    } else if (mode == Mode::Poly) {
        fprintf(stderr, "in mode 3\n");
    } else if (mode == Mode::CircleEllipse) {
        fprintf(stderr, "in mode 4\n");
    }
    fflush(stderr);

    // reset per-mode state
    showPreview = false;
    mousePressed = false;

    polyInProgress = false;
    polyVerts.clear();

    centerSet = false;

    clearCanvas();
}

void App::appendLine(std::vector<Pixel::Vertex>& out, int x0, int y0, int x1, int y1)
{
    // bresenhamLine appends into the vector you pass it.
    bresenhamLine(out, x0, y0, x1, y1);
}

static inline void plot8(std::vector<Pixel::Vertex>& out, int xc, int yc, int x, int y)
{
    out.emplace_back(xc + x, yc + y, 1.f, 1.f, 1.f);
    out.emplace_back(xc - x, yc + y, 1.f, 1.f, 1.f);
    out.emplace_back(xc + x, yc - y, 1.f, 1.f, 1.f);
    out.emplace_back(xc - x, yc - y, 1.f, 1.f, 1.f);

    out.emplace_back(xc + y, yc + x, 1.f, 1.f, 1.f);
    out.emplace_back(xc - y, yc + x, 1.f, 1.f, 1.f);
    out.emplace_back(xc + y, yc - x, 1.f, 1.f, 1.f);
    out.emplace_back(xc - y, yc - x, 1.f, 1.f, 1.f);
}

void App::midpointCircle(std::vector<Pixel::Vertex>& out, int xc, int yc, int r)
{
    if (r <= 0) {
        out.emplace_back(xc, yc, 1.f, 1.f, 1.f);
        return;
    }

    int x = 0;
    int y = r;
    int d = 1 - r;

    plot8(out, xc, yc, x, y);

    while (x < y)
    {
        x++;
        if (d < 0)
        {
            d += 2 * x + 1;
        }
        else
        {
            y--;
            d += 2 * (x - y) + 1;
        }
        plot8(out, xc, yc, x, y);
    }
}

static inline void plot4(std::vector<Pixel::Vertex>& out, int xc, int yc, int x, int y)
{
    out.emplace_back(xc + x, yc + y, 1.f, 1.f, 1.f);
    out.emplace_back(xc - x, yc + y, 1.f, 1.f, 1.f);
    out.emplace_back(xc + x, yc - y, 1.f, 1.f, 1.f);
    out.emplace_back(xc - x, yc - y, 1.f, 1.f, 1.f);
}

void App::midpointEllipse(std::vector<Pixel::Vertex>& out, int xc, int yc, int a, int b)
{
    // Degenerate cases
    if (a == 0 && b == 0) {
        out.emplace_back(xc, yc, 1.f, 1.f, 1.f);
        return;
    }
    if (a == 0) {
        // vertical line segment
        int y0 = yc - b, y1 = yc + b;
        appendLine(out, xc, y0, xc, y1);
        return;
    }
    if (b == 0) {
        // horizontal line segment
        int x0 = xc - a, x1 = xc + a;
        appendLine(out, x0, yc, x1, yc);
        return;
    }

    long long a2 = 1LL * a * a;
    long long b2 = 1LL * b * b;

    int x = 0;
    int y = b;

    long long dx = 2LL * b2 * x;
    long long dy = 2LL * a2 * y;

    // Region 1 decision
    long double d1 = (long double)b2 - (long double)a2 * b + 0.25L * (long double)a2;

    while (dx < dy)
    {
        plot4(out, xc, yc, x, y);

        if (d1 < 0)
        {
            x++;
            dx += 2LL * b2;
            d1 += (long double)dx + (long double)b2;
        }
        else
        {
            x++;
            y--;
            dx += 2LL * b2;
            dy -= 2LL * a2;
            d1 += (long double)dx - (long double)dy + (long double)b2;
        }
    }

    // Region 2 decision
    long double d2 =
        (long double)b2 * (x + 0.5L) * (x + 0.5L) +
        (long double)a2 * (y - 1.0L) * (y - 1.0L) -
        (long double)a2 * (long double)b2;

    while (y >= 0)
    {
        plot4(out, xc, yc, x, y);

        if (d2 > 0)
        {
            y--;
            dy -= 2LL * a2;
            d2 += (long double)a2 - (long double)dy;
        }
        else
        {
            y--;
            x++;
            dx += 2LL * b2;
            dy -= 2LL * a2;
            d2 += (long double)dx - (long double)dy + (long double)a2;
        }
    }
}


App::App() : Window(kWindowWidth, kWindowHeight, kWindowName, nullptr, nullptr)
{
    // GLFW boilerplate.
    glfwSetWindowUserPointer(pWindow, this);
    glfwSetCursorPosCallback(pWindow, cursorPosCallback);
    glfwSetFramebufferSizeCallback(pWindow, framebufferSizeCallback);
    glfwSetKeyCallback(pWindow, keyCallback);
    glfwSetMouseButtonCallback(pWindow, mouseButtonCallback);
    glfwSetScrollCallback(pWindow, scrollCallback);

    // Global OpenGL pipeline settings
    glViewport(0, 0, kWindowWidth, kWindowHeight);
    glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
    glLineWidth(1.0f);
    glPointSize(1.0f);

    // Initialize shaders and objects-to-render;
    pPixelShader = std::make_unique<Shader>("src/shader/pixel.vert.glsl",
                                            "src/shader/pixel.frag.glsl");

    shapes.emplace_back(std::make_unique<Pixel>(pPixelShader.get()));
}


void App::render()
{
    // Update all shader uniforms.
    pPixelShader->use();
    pPixelShader->setFloat("windowWidth", kWindowWidth);
    pPixelShader->setFloat("windowHeight", kWindowHeight);

    // Render all shapes.
    for (auto & s : shapes)
    {
        s->render();
    }
}
