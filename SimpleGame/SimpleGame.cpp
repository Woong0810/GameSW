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
#include <iostream>
#include <iomanip>
#include <memory>
#include <optional>
#include <sstream>
#include <fstream>
#include <thread>
#include <utility>
#include "Dependencies/glew.h"
#include "ApplicationInput.h"
#include "PrototypeRenderer.h"
#include "PrototypeWorld.h"
#include "TitleScreen.h"

namespace
{
std::unique_ptr<PrototypeRenderer> renderer;
std::unique_ptr<PrototypeWorld> world;
std::unique_ptr<CitySave::Slot> citySave;
std::optional<CitySave::State> checkpoint;
std::shared_ptr<MonitorExport> playMonitor;
TitleScreen titleScreen;
bool runInvalidationFailed = false, nightCompanionTests = false;
GLFWwindow *window = nullptr;
std::array<bool, GLFW_KEY_LAST + 1> keys = {};
bool focused = true, cursorInside = true;
int windowWidth = 1280, windowHeight = 800, framebufferWidth = 1280, framebufferHeight = 800;
double scrollRemainder = 0;
std::chrono::steady_clock::time_point lastTick;
bool showPerformance = true, vsync = false;
double sampleSeconds = 0, updateMs = 0, renderMs = 0, swapMs = 0, maxFrameMs = 0;
double sampleNpcMs = 0, maxNpcMs = 0;
double eventMs = 0;
unsigned sampleFrames = 0;
size_t sampleDrawCalls = 0, minDrawCalls = 0, maxDrawCalls = 0;

void Tick(float dt);

void UpdatePointer(double x, double y)
{
    if (!focused || !cursorInside || framebufferWidth<=0 || framebufferHeight<=0)
    {
        if (world) world->PointerOutside();
        else titleScreen.PointerOutside();
        return;
    }
    const int px = ApplicationInput::PixelCoordinate(x,framebufferWidth,windowWidth);
    const int py = ApplicationInput::PixelCoordinate(y,framebufferHeight,windowHeight);
    if (world) world->Pointer(px,py);
    else titleScreen.Pointer(px,py);
}

void ShowTitle()
{
    checkpoint.reset();
    std::wstring message;
    const bool playable = citySave && citySave->Available() && !runInvalidationFailed;
    if (runInvalidationFailed)
        message = L"종료된 플레이의 저장 기록을 정리하지 못했습니다. 저장 폴더를 확인하세요.";
    else if (!playable)
        message = L"저장 슬롯을 열 수 없습니다. 다른 게임 창이나 저장 폴더를 확인하세요.";
    else
    {
        checkpoint = citySave->Load();
        if (!checkpoint && citySave->Present())
            message = L"저장 기록을 읽을 수 없습니다. 새 게임을 시작할 수 있습니다.";
    }
    titleScreen.Show(TitleScreen::Mode::Title, playable, checkpoint.has_value(), std::move(message));
}

void StartPlay(const CitySave::State *saved)
{
    if (!playMonitor) playMonitor = std::make_shared<MonitorExport>();
    world = std::make_unique<PrototypeWorld>(*renderer, playMonitor, saved);
    world->EnableNightCompanionTests(nightCompanionTests);
    checkpoint.reset();
    keys.fill(false);
    lastTick = std::chrono::steady_clock::now();
}

void ApplyTitleAction(TitleScreen::Action action)
{
    using Action = TitleScreen::Action;
    switch (action)
    {
    case Action::Continue:
        if (checkpoint) StartPlay(&*checkpoint);
        break;
    case Action::NewGame:
        if (citySave->Present())
            titleScreen.Show(TitleScreen::Mode::ConfirmNew, true, checkpoint.has_value());
        else
            StartPlay(nullptr);
        break;
    case Action::ConfirmNew:
        if (citySave->Invalidate())
            StartPlay(nullptr);
        else
            titleScreen.Show(TitleScreen::Mode::ConfirmNew, true, checkpoint.has_value(),
                L"기존 저장 기록을 지우지 못했습니다. 저장 폴더를 확인하세요.");
        break;
    case Action::ReturnToTitle:
        ShowTitle();
        break;
    case Action::None:
        break;
    }
}

void Release()
{
    // Destroy GPU owners before destroying the window/current GL context.
    world.reset();
    playMonitor.reset();
    citySave.reset();
    renderer.reset();
}

struct WindowLifetime
{
    ~WindowLifetime()
    {
        if (window) glfwMakeContextCurrent(window);
        Release();
        if (window) glfwDestroyWindow(window);
        window=nullptr;
        glfwTerminate();
    }
};

void ErrorCallback(int code, const char *description)
{
    std::cerr << "[GLFW] " << code << ": " << description << '\n';
}

void Display()
{
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const double interval = std::chrono::duration<double>(start - lastTick).count();
    lastTick = start;
    Tick((std::min)(.05f, static_cast<float>(interval)));
    const auto updated = Clock::now();
    if (world) world->Render();
    else titleScreen.Draw(*renderer);
    const auto rendered = Clock::now();
    const auto swapping = Clock::now();
    glfwSwapBuffers(window);
    const auto done = Clock::now();
    if (!world) return;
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
             << renderMs / sampleFrames << " / SWAP " << swapMs / sampleFrames << " MS / EVENTS " << eventMs/sampleFrames << " MS";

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
                   << " INSTANCING=" << renderer->BuildingInstancingStatus() << " VSYNC REQUEST=" << (vsync ? "ON" : "OFF");
            std::cout << report.str() << '\n';
        }

        sampleSeconds = updateMs = renderMs = swapMs = maxFrameMs = 0;
        sampleNpcMs = maxNpcMs = 0;
        eventMs=0;
        sampleFrames = 0;
        sampleDrawCalls = minDrawCalls = maxDrawCalls = 0;
    }
}

void Tick(float dt)
{
    if (!world)
        return;

    if (!focused)
    {
        keys.fill(false);
        world->PointerOutside();
    }
    const float horizontal = (keys[GLFW_KEY_D] ? 1.f : 0.f) - (keys[GLFW_KEY_A] ? 1.f : 0.f);
    const float vertical = (keys[GLFW_KEY_S] ? 1.f : 0.f) - (keys[GLFW_KEY_W] ? 1.f : 0.f);
    const bool running = focused && keys[GLFW_KEY_LEFT_SHIFT];

    if (focused)
    {
        // Refresh aiming when the camera moves under a stationary cursor.
        double x=0,y=0;
        glfwGetCursorPos(window,&x,&y);
        UpdatePointer(x,y);
        world->Update(dt, horizontal, vertical, running);
        if (world->ExpeditionFailed())
        {
            runInvalidationFailed = !citySave->Invalidate();
            checkpoint.reset();
            world.reset();
            keys.fill(false);
            titleScreen.Show(TitleScreen::Mode::GameOver, false, false, runInvalidationFailed ?
                L"종료된 플레이의 저장 기록을 정리하지 못했습니다." : L"");
            return;
        }
        if (const auto saved = world->TakeReturnCheckpoint())
            world->ReportReturnSave(citySave->Write(*saved));
    }
}

void FramebufferSize(GLFWwindow *, int width, int height)
{
    const bool changed=framebufferWidth!=width || framebufferHeight!=height;
    framebufferWidth=width; framebufferHeight=height;
    if (renderer && changed && width>0 && height>0)
        renderer->Resize(width, height);
}

void WindowSize(GLFWwindow *, int width, int height)
{
    windowWidth=width; windowHeight=height;
}

void Focus(GLFWwindow *, int value)
{
    focused=value==GLFW_TRUE;
    keys.fill(false); scrollRemainder=0;
    if (world) world->PointerOutside();
    else titleScreen.PointerOutside();
    lastTick=std::chrono::steady_clock::now();
    sampleSeconds=updateMs=renderMs=swapMs=maxFrameMs=sampleNpcMs=maxNpcMs=eventMs=0;
    sampleFrames=0; sampleDrawCalls=minDrawCalls=maxDrawCalls=0;
}

void KeyDown(unsigned char key, int modifiers)
{
    const auto lower=key;
    if (!world || world->InSceneTransition())
        return;

    if (world->SleepKey(lower))
        return;

    if (lower == ApplicationInput::DebugRemoveEssenceCommand)
    {
        world->DebugRemoveEssence();
        return;
    }

    if ((lower == 'm' || lower == 27) && world->LabyrinthKey(lower))
        return;

    if (world->EconomyKey(lower) || world->TransportKey(lower))
        return;

    if (world->LabyrinthKey(lower, (modifiers & GLFW_MOD_CONTROL) != 0))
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
            world->ObserveNpcChat((modifiers & GLFW_MOD_SHIFT) != 0);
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
        world->ToggleNpcTime((modifiers & GLFW_MOD_SHIFT) != 0);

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

void SpecialKey(int key, int modifiers)
{
    if (!world || world->InSceneTransition())
        return;

    if (key == GLFW_KEY_F1)
        world->ToggleGrid();

    if (key == GLFW_KEY_F2)
        world->ToggleAtmosphere();
    auto &post = renderer->Post();

    if (key == GLFW_KEY_F3)
        post.enabled = !post.enabled;

    if (key == GLFW_KEY_F4)
        post.bloom = !post.bloom;

    if (key == GLFW_KEY_F5)
        post.vignette = !post.vignette;

    if (key == GLFW_KEY_F6)
        post.edgeBlur = !post.edgeBlur;

    if (key == GLFW_KEY_F7)
        post.environment = !post.environment;

    if (key == GLFW_KEY_F8)
        renderer->ReloadEnvironment();

    if (key == GLFW_KEY_F9)
        renderer->ToggleBuildingInstancing();

    if (key == GLFW_KEY_F12)
    {
        if (modifiers & GLFW_MOD_SHIFT)
            world->ToggleDebugInvulnerability();
        else
            world->PreviewStatusMessage();
    }

    if (key == GLFW_KEY_F10)
    {
        showPerformance = !showPerformance;
        std::cout << "[PERF] console logging " << (showPerformance ? "ON" : "OFF") << '\n';
    }

    if (key == GLFW_KEY_F11)
    {
        vsync=!vsync;
        glfwSwapInterval(vsync ? 1 : 0);
    }
}

void KeyCallback(GLFWwindow *, int key, int, int action, int modifiers)
{
    if (key<0 || key>GLFW_KEY_LAST) return;
    if (action==GLFW_RELEASE) { keys[key]=false; return; }
    if (!focused || action!=GLFW_PRESS || keys[key]) return;
    keys[key]=true;
    if (!world)
    {
        ApplyTitleAction(titleScreen.Key(key));
        return;
    }
    if (key>=GLFW_KEY_F1 && key<=GLFW_KEY_F12) SpecialKey(key,modifiers);
    else if (const auto command=ApplicationInput::Command(key,modifiers)) KeyDown(command,modifiers);
}

void Wheel(GLFWwindow *, double, double offset)
{
    if (!world || !focused || world->InSceneTransition()) return;
    double x=0,y=0; glfwGetCursorPos(window,&x,&y); UpdatePointer(x,y);
    const int steps=ApplicationInput::ScrollSteps(scrollRemainder,offset);
    const int direction=steps>0 ? 1 : -1;
    for (int i=0;i<std::abs(steps);++i)
        if (!world->EconomyScroll(direction)) world->Zoom(direction);
}

void Mouse(GLFWwindow *, int button, int action, int modifiers)
{
    if (!focused) return;

    double x=0,y=0; glfwGetCursorPos(window,&x,&y);
    UpdatePointer(x,y);
    if (!world)
    {
        if (button == GLFW_MOUSE_BUTTON_LEFT)
            ApplyTitleAction(titleScreen.Click(action == GLFW_PRESS,framebufferWidth,framebufferHeight));
        return;
    }
    if (button == GLFW_MOUSE_BUTTON_LEFT)
        world->PointerButton(action == GLFW_PRESS);
    if (action != GLFW_PRESS || world->InSceneTransition())
        return;

    // Consume the whole inventory click, including its close button. Never
    // attack through UI that was just closed by the same mouse event.
    const int px=ApplicationInput::PixelCoordinate(x,framebufferWidth,windowWidth);
    const int py=ApplicationInput::PixelCoordinate(y,framebufferHeight,windowHeight);
    if (button == GLFW_MOUSE_BUTTON_LEFT && !world->EconomyClick(px, py))
        world->StartPlayerAttack(false,(modifiers & GLFW_MOD_CONTROL)!=0);
    if (button == GLFW_MOUSE_BUTTON_RIGHT)
        world->StartPlayerAttack(true,(modifiers & GLFW_MOD_CONTROL)!=0);
}

void Motion(GLFWwindow *, double x, double y)
{
    UpdatePointer(x,y);
}

void Entry(GLFWwindow *, int value)
{
    cursorInside=value==GLFW_TRUE;
    if (!cursorInside)
    {
        if (world) world->PointerOutside();
        else titleScreen.PointerOutside();
    }
}
}

int main(int argc, char **argv)
{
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
    glfwSetErrorCallback(ErrorCallback);
    if (!glfwInit()) return 1;
    WindowLifetime lifetime;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DOUBLEBUFFER,GLFW_TRUE);
    glfwWindowHint(GLFW_RED_BITS,8); glfwWindowHint(GLFW_GREEN_BITS,8); glfwWindowHint(GLFW_BLUE_BITS,8);
    glfwWindowHint(GLFW_ALPHA_BITS,8); glfwWindowHint(GLFW_DEPTH_BITS,24);
    glfwWindowHint(GLFW_SAMPLES,0);
    if (playerSmoke) glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    window=glfwCreateWindow(1280,800,"Dungeon & Stone | Rafdonia Districts 5 and 7",nullptr,nullptr);
    if (!window)
        return 1;
    glfwMakeContextCurrent(window);
    glfwGetWindowSize(window,&windowWidth,&windowHeight);
    glfwGetFramebufferSize(window,&framebufferWidth,&framebufferHeight);
    focused=glfwGetWindowAttrib(window,GLFW_FOCUSED)==GLFW_TRUE;
    glewExperimental = GL_TRUE;
    const GLenum status = glewInit();

    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 required. GLEW: " << glewGetErrorString(status) << '\n';
        return 1;
    }

    // Older GLEW may leave GL_INVALID_ENUM after probing a core context.
    while (glGetError() != GL_NO_ERROR)
    {
    }

    glfwSwapInterval(1);
    vsync=true;
    renderer = std::make_unique<PrototypeRenderer>(framebufferWidth, framebufferHeight);

    if (!renderer->Ready())
    {
        std::cerr << "Renderer initialization failed. See shader diagnostics above.\n";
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
        std::vector<unsigned char> pixels(static_cast<size_t>(framebufferWidth)*framebufferHeight*3);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, framebufferWidth, framebufferHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        const GLenum error = glGetError();
        const char *captureName = citySmoke ? "player-city-smoke.ppm" : "player-model-smoke.ppm";
        std::ofstream capture(captureName, std::ios::binary);
        capture << "P6\n" << framebufferWidth << ' ' << framebufferHeight << "\n255\n";
        for (int row = framebufferHeight-1; row >= 0; --row)
            capture.write(reinterpret_cast<const char *>(pixels.data()+static_cast<size_t>(row)*framebufferWidth*3), framebufferWidth*3);
        std::cout << "[PLAYER TEST] GL error=" << error << " capture=" << captureName << '\n';
        return error == GL_NO_ERROR && capture ? 0 : 3;
    }
    citySave = std::make_unique<CitySave::Slot>();
    ShowTitle();
    glfwSetFramebufferSizeCallback(window,FramebufferSize);
    glfwSetWindowSizeCallback(window,WindowSize);
    glfwSetWindowFocusCallback(window,Focus);
    glfwSetKeyCallback(window,KeyCallback);
    glfwSetScrollCallback(window,Wheel);
    glfwSetMouseButtonCallback(window,Mouse);
    glfwSetCursorPosCallback(window,Motion);
    glfwSetCursorEnterCallback(window,Entry);
    lastTick = std::chrono::steady_clock::now();
    std::cout
        << "Default: district 7 dimension square (21 blocks). K rebuilds current district and resets test inventory.\n"
        << "F at district connection: travel between districts 5 and 7, retaining inventory and time.\n"
        << "Scenes: P block plan | J lodging sample | 0 old market sample | 8 city plan | 9 street sample\n"
        << "WASD walk | LEFT SHIFT fast | Q/E orbit | V pitch | wheel zoom | -/+ player speed\n"
        << "Mouse aims body, shield and attacks; WASD movement is independent (strafe/backpedal).\n"
        << "LEFT CLICK main-hand attack (right hand) | RIGHT CLICK offhand attack (left hand)\n"
        << "F talk/next/close | speed 0.5x to 8x, step 0.5x\n"
        << "Carriages: F open | 1-4 destination | F travel (500 stones) | Backspace cancel\n"
        << "TAB inventory | M map | click item icons, hover for details | F exchange clerk\n"
        << "Labyrinth: T inspect/absorb essence | 1-3 essence skills | Shift+Delete clear absorbed essence (debug)\n"
        << "F9 GPU instancing comparison | F12 status-message UI sample (no combat damage)\n"
        << "Shift+F12 toggle player invulnerability (debug)\n"
        << "K scene: R return to square | G tour facilities and district connection | H base HUD\n"
        << "K scene: 1 overview | 2 default walk camera | 3 higher walk camera\n"
        << "K camera only: 4 square/market | 5 inn/workshop | 6 administration | 7 guild HQ\n"
        << "K camera only: B branch | N carriage station | T exchange | Y lodging | U logistics\n"
        << "Plans: 1 overview | 2 alternate angle | L road visibility (R unbound)\n"
        << "P focus: 3 market | 4 HQ | 5 administration | N station | B branch\n"
        << "8 focus: 3 imperial | 4 residential | 5 commercial | 6 farmland | 7 district 14\n"
        << "Time: click the top-right speed button | NPC: J observe / Shift+J test | X pause/resume\n"
        << "F1 place/NPC labels or measurements | F2 lighting | ESC close menu | Window X exit\n"
        << "Occluding buildings always fade automatically, independently of post FX.\n"
        << "F3 post FX | F4 bloom | F5 vignette | F6 edge blur | F7 environment\n"
        << "F8 reload executable's Assets/Environment/environment.hdr | [/] exposure\n"
        << "F10 performance console logging (0.5s) | F11 vsync | use Release x64 for FPS review.\n"
        << "Inventory/travel UI blocks movement and ordinary shortcuts; function keys remain active.\n"
        << "Inventory consumes the wheel (no camera zoom); cave monsters/time are NOT paused.\n"
        << "Full city generation is inactive. Artistic post FX are OFF by default.\n";
    while (!glfwWindowShouldClose(window))
    {
        const auto eventsBegin=std::chrono::steady_clock::now();
        glfwPollEvents();
        eventMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-eventsBegin).count();
        if (glfwWindowShouldClose(window)) break;
        if (glfwGetWindowAttrib(window,GLFW_ICONIFIED) || framebufferWidth<=0 || framebufferHeight<=0)
        {
            glfwWaitEventsTimeout(.1);
            lastTick=std::chrono::steady_clock::now();
            continue;
        }
        if (!focused) glfwWaitEventsTimeout(.03);
        if (glfwWindowShouldClose(window)) break;
        if (glfwGetWindowAttrib(window,GLFW_ICONIFIED) || framebufferWidth<=0 || framebufferHeight<=0)
        { lastTick=std::chrono::steady_clock::now(); continue; }
        if (!vsync) std::this_thread::yield();
        // One simulation update/render/swap per foreground iteration. No fixed sleep on top of VSync.
        Display();
    }
    return 0;
}
