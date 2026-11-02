/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/

#include "stdafx.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <iostream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <fstream>
#include <Windows.h>
#include "Dependencies/glew.h"
#include "Dependencies/wglew.h"
#include "Dependencies/freeglut.h"
#include "PrototypeRenderer.h"
#include "PrototypeWorld.h"

namespace
{
std::unique_ptr<PrototypeRenderer> renderer;
std::unique_ptr<PrototypeWorld> world;
std::array<bool, 256> keys = {};
std::chrono::steady_clock::time_point lastTick;
bool showPerformance = true, vsync = false;
double sampleSeconds = 0, updateMs = 0, renderMs = 0, swapMs = 0, maxFrameMs = 0;
double sampleNpcMs = 0, maxNpcMs = 0;
unsigned sampleFrames = 0;
size_t sampleDrawCalls = 0, minDrawCalls = 0, maxDrawCalls = 0;

void Tick(float dt);

void Idle()
{
    // Presentation paces focused rendering when vsync is enabled. Do not add
    // a fixed 16 ms wait AFTER doing CPU work. Yield in uncapped/background mode.
    if (!vsync)
        SwitchToThread(); // No timer-granularity frame cap in diagnostic mode.
    if (GetForegroundWindow() != GetActiveWindow())
        Sleep(30);
    glutPostRedisplay();
}

void Release()
{
    // freeglut calls the close callback while its GL context is still current.
    world.reset();
    renderer.reset();
}

void Display()
{
    if (!world)
        return;

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const double interval = std::chrono::duration<double>(start - lastTick).count();
    lastTick = start;
    Tick((std::min)(.05f, static_cast<float>(interval)));
    const auto updated = Clock::now();
    world->Render();
    const auto rendered = Clock::now();
    const auto swapping = Clock::now();
    glutSwapBuffers();
    const auto done = Clock::now();
    const size_t draws = renderer->DrawCallCount();
    minDrawCalls = sampleFrames ? (std::min)(minDrawCalls, draws) : draws;
    maxDrawCalls = (std::max)(maxDrawCalls, draws);
    sampleDrawCalls += draws;
    sampleSeconds += interval;
    ++sampleFrames;
    updateMs += std::chrono::duration<double, std::milli>(updated - start).count();
    renderMs += std::chrono::duration<double, std::milli>(rendered - updated).count();
    swapMs += std::chrono::duration<double, std::milli>(done - swapping).count();
    maxFrameMs = (std::max)(maxFrameMs, interval * 1000);
    sampleNpcMs += world->NpcUpdateMilliseconds();
    maxNpcMs = (std::max)(maxNpcMs, static_cast<double>(world->NpcUpdateMilliseconds()));

    if (sampleSeconds >= .5)
    {
        std::ostringstream frame, cost;
        frame << std::fixed << std::setprecision(1) << "FPS " << sampleFrames / sampleSeconds << " / FRAME "
              << sampleSeconds * 1000 / sampleFrames << " MS / MAX " << maxFrameMs << " MS";
        cost << std::fixed << std::setprecision(2) << "CPU UPDATE " << updateMs / sampleFrames << " / RENDER "
             << renderMs / sampleFrames << " / SWAP " << swapMs / sampleFrames << " MS";

        if (showPerformance)
        {
            std::ostringstream report;
            report << "[PERF] " << frame.str() << " | DRAW CALLS/FRAME last=" << draws << " avg=" << std::fixed
                   << std::setprecision(1) << static_cast<double>(sampleDrawCalls) / sampleFrames
                   << " min=" << minDrawCalls << " max=" << maxDrawCalls << " | " << cost.str()
                   << " | TRI=" << renderer->TriangleCount() << " GPU INST=" << renderer->InstancedBuildingCount()
                   << " BATCH=" << renderer->BuildingDrawCount() << " STATIC TRI=" << world->StaticTriangleCount()
                   << " MODELS=" << world->BuildingModelCount() << " PLACED=" << world->BuildingPlacementCount()
                   << " PROPS=" << world->InteriorPropCount() << " NPC=" << world->VisibleNpcCount() << "/"
                   << world->NpcCount() << " NPC WAIT=" << world->WaitingNpcCount()
                   << " NPC MS avg/max=" << std::setprecision(2) << sampleNpcMs / sampleFrames << "/" << maxNpcMs
                   << " PATH=" << world->NpcPathSearchCount()
                   << " DECISION=" << world->NpcDecisionCount()
                   << " SOCIAL=" << world->NpcSocialCheckCount() << " BODY CAND=" << world->NpcCollisionCandidateCount()
                   << " INSTANCING=" << renderer->BuildingInstancingStatus() << " VSYNC=" << (vsync ? "ON" : "OFF");
            std::cout << report.str() << '\n';
        }

        sampleSeconds = updateMs = renderMs = swapMs = maxFrameMs = 0;
        sampleNpcMs = maxNpcMs = 0;
        sampleFrames = 0;
        sampleDrawCalls = minDrawCalls = maxDrawCalls = 0;
    }
}

void Tick(float dt)
{
    if (!world)
        return;

    // Avoid stuck movement when the user switches to another application.
    const bool focused = GetForegroundWindow() == GetActiveWindow();

    if (!focused)
    {
        keys.fill(false);
        world->PointerOutside();
    }
    const float horizontal = (keys['d'] ? 1.f : 0.f) - (keys['a'] ? 1.f : 0.f);
    const float vertical = (keys['s'] ? 1.f : 0.f) - (keys['w'] ? 1.f : 0.f);
    const bool running = focused && (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;

    if (focused)
    {
        // Also seed aiming before the first motion event and when the camera
        // moves under a stationary cursor. Coordinates match freeglut's client pixels.
        POINT cursor{};
        if (GetCursorPos(&cursor) && ScreenToClient(GetActiveWindow(), &cursor))
            world->Pointer(cursor.x, cursor.y);
        world->Update(dt, horizontal, vertical, running);
    }
}

void Reshape(int width, int height)
{
    if (renderer)
        renderer->Resize(width, height);
}

void KeyDown(unsigned char key, int, int)
{
    const auto lower = static_cast<unsigned char>(std::tolower(key));
    const bool first = !keys[lower];
    keys[lower] = true;

    if (!world || !first)
        return;

    if (world->SleepKey(lower))
        return;

    if (key == 27)
    {
        if (world->EconomyKey(key))
            return;
        glutLeaveMainLoop();
        return;
    }

    const bool skipNpcTime = lower == 'm' && (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    if (lower == 'm' && !skipNpcTime && world->LabyrinthKey(lower))
        return;

    if (world->EconomyKey(lower) || world->TransportKey(lower))
        return;

    if (skipNpcTime)
    {
        world->SkipNpcTime();
        return;
    }

    if (world->LabyrinthKey(lower))
        return;

    if (lower == 'q')
        world->Rotate(-1);

    if (lower == 'e')
        world->Rotate(1);

    if (lower == 'v')
        world->TogglePitch();

    if (lower == 'r')
        world->ResetStudy();

    if (lower == 'h')
        world->ToggleHud();

    if (lower >= '1' && lower <= '7')
        world->Focus(lower - '0');

    if (lower == 'b')
        world->Focus(10);

    if (lower == 'n')
        world->Focus(11);

    if (lower == 't')
        world->Focus(12);

    if (lower == 'y')
        world->Focus(13);

    if (lower == 'u')
        world->Focus(14);

    if (lower == 'o')
        world->Focus(15);

    if (lower == 'g')
        world->NextDistrictFacility();

    if (lower == 'p')
        world->SelectDistrictPlan();

    if (lower == 'j')
    {
        if (world->NpcObservationAvailable())
            world->ObserveNpcChat((glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0);
        else
            world->SelectLodgingStudy();
        return; // Exactly one context-specific action; never switch scenes before observing NPCs.
    }

    if (lower == 'k')
        world->SelectDistrictWorld();

    if (lower == '8')
        world->SelectStudy(true);

    if (lower == '9')
        world->SelectStudy(false);

    if (lower == '0')
        world->SelectMarketStudy();

    if (lower == 'l')
        world->ToggleLayoutRoads();

    if (lower == 'x')
        world->ToggleNpcTime();

    if (lower == 'f')
    {
        if (!world->InteractDistrict() && !world->InteractExchange() && !world->InteractTransport())
            world->InteractNpc();
    }

    if (lower == '+')
        world->AdjustPlayerSpeed(1);

    if (lower == '-')
        world->AdjustPlayerSpeed(-1);

    if (lower == '[')
        renderer->Post().exposure = (std::max)(.1f, renderer->Post().exposure - .1f);

    if (lower == ']')
        renderer->Post().exposure = (std::min)(5.f, renderer->Post().exposure + .1f);
}

void KeyUp(unsigned char key, int, int)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void SpecialKey(int key, int, int)
{
    if (!world)
        return;

    if (key == GLUT_KEY_F1)
        world->ToggleGrid();

    if (key == GLUT_KEY_F2)
        world->ToggleAtmosphere();
    auto &post = renderer->Post();

    if (key == GLUT_KEY_F3)
        post.enabled = !post.enabled;

    if (key == GLUT_KEY_F4)
        post.bloom = !post.bloom;

    if (key == GLUT_KEY_F5)
        post.vignette = !post.vignette;

    if (key == GLUT_KEY_F6)
        post.edgeBlur = !post.edgeBlur;

    if (key == GLUT_KEY_F7)
        post.environment = !post.environment;

    if (key == GLUT_KEY_F8)
        renderer->ReloadEnvironment();

    if (key == GLUT_KEY_F9)
        renderer->ToggleBuildingInstancing();

    if (key == GLUT_KEY_F12)
        world->PreviewStatusMessage();

    if (key == GLUT_KEY_F10)
    {
        showPerformance = !showPerformance;
        std::cout << "[PERF] console logging " << (showPerformance ? "ON" : "OFF") << '\n';
    }

    if (key == GLUT_KEY_F11 && WGLEW_EXT_swap_control && wglSwapIntervalEXT)
    {
        if (wglSwapIntervalEXT(vsync ? 0 : 1))
            vsync = !vsync;
    }
}

void Wheel(int, int direction, int x, int y)
{
    if (world)
        world->Pointer(x, y);
    if (world && !world->EconomyScroll(direction))
        world->Zoom(direction);
}

void Mouse(int button, int state, int x, int y)
{
    if (!world)
        return;

    world->Pointer(x, y); // Click coordinates are authoritative even without a motion event.
    if (button == GLUT_LEFT_BUTTON)
        world->PointerButton(state == GLUT_DOWN);
    if (state != GLUT_DOWN)
        return;

    // Consume the whole inventory click, including its close button. Never
    // attack through UI that was just closed by the same mouse event.
    if (button == GLUT_LEFT_BUTTON && !world->EconomyClick(x, y))
        world->StartPlayerAttack(false,(glutGetModifiers() & GLUT_ACTIVE_CTRL)!=0);
    if (button == GLUT_RIGHT_BUTTON)
        world->StartPlayerAttack(true,(glutGetModifiers() & GLUT_ACTIVE_CTRL)!=0);
}

void Motion(int x, int y)
{
    if (world)
        world->Pointer(x, y);
}

void Entry(int state)
{
    if (world && state == GLUT_LEFT)
        world->PointerOutside();
}
}

int main(int argc, char **argv)
{
    bool nightCompanionTests=false;
    for (int i=1;i<argc;)
        if (std::string(argv[i])=="--night-companion-test")
        {
            nightCompanionTests=true;
            for (int j=i;j+1<argc;++j) argv[j]=argv[j+1];
            --argc; argv[argc]=nullptr;
        }
        else ++i;
    const bool citySmoke = argc > 1 && std::string(argv[1]) == "--player-city-smoke";
    const bool playerSmoke = citySmoke || (argc > 1 && std::string(argv[1]) == "--player-model-smoke");
    if (playerSmoke) argc = 1;
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(1280, 800);
    const int window = glutCreateWindow("Dungeon & Stone | Rafdonia Districts 5 and 7");

    if (window <= 0)
        return 1;

    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    const GLenum status = glewInit();

    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 required. GLEW: " << glewGetErrorString(status) << '\n';
        glutDestroyWindow(window);
        return 1;
    }

    // Older GLEW may leave GL_INVALID_ENUM after probing a core context.
    while (glGetError() != GL_NO_ERROR)
    {
    }

    if (WGLEW_EXT_swap_control && wglSwapIntervalEXT)
        vsync = wglSwapIntervalEXT(1) != FALSE;
    renderer = std::make_unique<PrototypeRenderer>(1280, 800);

    if (!renderer->Ready())
    {
        std::cerr << "Renderer initialization failed. See shader diagnostics above.\n";
        renderer.reset();
        glutDestroyWindow(window);
        return 1;
    }

    if (playerSmoke)
    {
        if (!renderer->PreparePlayerModel()) return 2;
        renderer->Post().enabled = false;
        renderer->Begin(0, false, {});
        renderer->SetDepthEnabled(true);
        const BuildingCamera camera = {0, 1.65f, 0, .8660254f, .5f, .9393727f, .3428978f, 180};
        renderer->DrawPlayerModel(camera, 0, 0, 0, CharacterDimensions::PlayerHeight, 0, {1,1,1,1});
        renderer->SetDepthEnabled(false);
        renderer->EndScene();
        if (citySmoke)
        {
            world = std::make_unique<PrototypeWorld>(*renderer);
            world->Focus(2);
            world->Zoom(12);
            world->Update(.016f, 0, 0, false);
            world->Render();
        }
        glFinish();
        std::vector<unsigned char> pixels(1280*800*3);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, 1280, 800, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        const GLenum error = glGetError();
        const char *captureName = citySmoke ? "player-city-smoke.ppm" : "player-model-smoke.ppm";
        std::ofstream capture(captureName, std::ios::binary);
        capture << "P6\n1280 800\n255\n";
        for (int row = 799; row >= 0; --row)
            capture.write(reinterpret_cast<const char *>(pixels.data()+row*1280*3), 1280*3);
        std::cout << "[PLAYER TEST] GL error=" << error << " capture=" << captureName << '\n';
        world.reset();
        renderer.reset();
        glutDestroyWindow(window);
        return error == GL_NO_ERROR && capture ? 0 : 3;
    }
    world = std::make_unique<PrototypeWorld>(*renderer);
    world->EnableNightCompanionTests(nightCompanionTests);
    glutDisplayFunc(Display);
    glutReshapeFunc(Reshape);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(SpecialKey);
    glutMouseWheelFunc(Wheel);
    glutMouseFunc(Mouse);
    glutMotionFunc(Motion);
    glutPassiveMotionFunc(Motion);
    glutEntryFunc(Entry);
    glutCloseFunc(Release);
    glutIgnoreKeyRepeat(1);
    lastTick = std::chrono::steady_clock::now();
    glutIdleFunc(Idle);
    std::cout
        << "Default: district 7 dimension square (21 blocks). K rebuilds current district and resets test inventory.\n"
        << "F at district connection: travel between districts 5 and 7, retaining inventory and time.\n"
        << "Scenes: P block plan | J lodging sample | 0 old market sample | 8 city plan | 9 street sample\n"
        << "WASD walk | LEFT SHIFT fast | Q/E orbit | V pitch | wheel zoom | -/+ player speed\n"
        << "Mouse aims body, shield and attacks; WASD movement is independent (strafe/backpedal).\n"
        << "LEFT CLICK main-hand attack (right hand) | RIGHT CLICK offhand attack (left hand); SPACE unbound.\n"
        << "F talk/next/close | speed 0.5x to 8x, step 0.5x\n"
        << "Carriages: F open | 1-4 destination | F travel (500 stones) | Backspace cancel\n"
        << "I inventory open/close | F exchange clerk | 1 grade 9 / 2 grade 8 / 3 all | F confirm | I close\n"
        << "Inventory: click +/- or 1-3 to expand status; wheel scrolls details; click rows/stones for information.\n"
        << "F9 GPU instancing comparison | F12 status-message UI sample (no combat damage)\n"
        << "K scene: R return to square | G tour facilities and district connection | H base HUD\n"
        << "K scene: 1 overview | 2 default walk camera | 3 higher walk camera\n"
        << "K camera only: 4 square/market | 5 inn/workshop | 6 administration | 7 guild HQ\n"
        << "K camera only: B branch | N carriage station | T exchange | Y lodging | U logistics\n"
        << "Plans: 1 overview | 2 alternate angle | L road visibility (R unbound)\n"
        << "P focus: 3 market | 4 HQ | 5 administration | N station | B branch\n"
        << "8 focus: 3 imperial | 4 residential | 5 commercial | 6 farmland | 7 district 14\n"
        << "K NPC schedule: M advance 4 hours | X pause/resume\n"
        << "F1 place/NPC labels or measurements | F2 lighting | ESC exit application\n"
        << "Occluding buildings always fade automatically, independently of post FX.\n"
        << "F3 post FX | F4 bloom | F5 vignette | F6 edge blur | F7 environment\n"
        << "F8 reload executable's Assets/Environment/environment.hdr | [/] exposure\n"
        << "F10 performance console logging (0.5s) | F11 vsync | use Release x64 for FPS review.\n"
        << "Inventory/travel UI blocks movement and ordinary shortcuts; function keys remain active.\n"
        << "Inventory consumes the wheel (no camera zoom); cave monsters/time are NOT paused.\n"
        << "Full city generation is inactive. Artistic post FX are OFF by default.\n";
    glutMainLoop();

    // Normally Release has already been called by freeglut.
    Release();
    return 0;
}
