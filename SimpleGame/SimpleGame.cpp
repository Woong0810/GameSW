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
#include <memory>
#include <Windows.h>
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "PrototypeRenderer.h"
#include "PrototypeWorld.h"

namespace
{
    std::unique_ptr<PrototypeRenderer> renderer;
    std::unique_ptr<PrototypeWorld> world;
    std::array<bool,256> keys = {};
    std::chrono::steady_clock::time_point lastTick;

    void Release()
    {
        // freeglut calls the close callback while its GL context is still current.
        world.reset();
        renderer.reset();
    }

    void Display()
    {
        if (!world) return;
        world->Render();
        glutSwapBuffers();
    }

    void Tick(int)
    {
        if (!world) return;
        const auto now=std::chrono::steady_clock::now();
        const float dt=(std::min)(.05f,std::chrono::duration<float>(now-lastTick).count());
        lastTick=now;
        // Avoid stuck movement when the user switches to another application.
        const bool focused=GetForegroundWindow()==GetActiveWindow();
        if (!focused) keys.fill(false);
        const float horizontal=(keys['d'] ? 1.f : 0.f)-(keys['a'] ? 1.f : 0.f);
        const float vertical=(keys['s'] ? 1.f : 0.f)-(keys['w'] ? 1.f : 0.f);
        const bool running=focused && (GetAsyncKeyState(VK_LSHIFT)&0x8000)!=0;
        if (focused) world->Update(dt,horizontal,vertical,running);
        glutPostRedisplay();
        glutTimerFunc(16,Tick,0);
    }

    void Reshape(int width,int height)
    {
        if (renderer) renderer->Resize(width,height);
    }

    void KeyDown(unsigned char key,int,int)
    {
        const auto lower=static_cast<unsigned char>(std::tolower(key));
        const bool first=!keys[lower];
        keys[lower]=true;
        if (!world || !first) return;
        if (key==27) { glutLeaveMainLoop(); return; }
        if (lower=='e') world->Interact();
        if (lower=='j') world->Attack();
        if (lower=='k') world->RemoveEssence();
        if (lower=='q') world->UseTrap();
        if (lower=='c') world->UseMedicine();
        if (lower=='t') world->WaitForOpening();
        if (lower=='r') world->RestartAfterDeath();
        if (lower=='h') world->ToggleHud();
        if (lower>='1' && lower<='3') world->Absorb(lower-'1');
        if (lower=='+' || lower=='=') world->Zoom(1);
        if (lower=='-') world->Zoom(-1);
        if (lower=='[') renderer->Post().exposure=(std::max)(.1f,renderer->Post().exposure-.1f);
        if (lower==']') renderer->Post().exposure=(std::min)(5.f,renderer->Post().exposure+.1f);
    }

    void KeyUp(unsigned char key,int,int)
    {
        keys[static_cast<unsigned char>(std::tolower(key))]=false;
    }

    void SpecialKey(int key,int,int)
    {
        if (!world) return;
        if (key==GLUT_KEY_F1) world->ToggleGrid();
        if (key==GLUT_KEY_F2) world->ToggleAtmosphere();
        auto& post=renderer->Post();
        if (key==GLUT_KEY_F3) post.enabled=!post.enabled;
        if (key==GLUT_KEY_F4) post.bloom=!post.bloom;
        if (key==GLUT_KEY_F5) post.vignette=!post.vignette;
        if (key==GLUT_KEY_F6) post.edgeBlur=!post.edgeBlur;
        if (key==GLUT_KEY_F7) post.environment=!post.environment;
        if (key==GLUT_KEY_F8) renderer->ReloadEnvironment();
    }

    void Wheel(int,int direction,int,int)
    {
        if (world) world->Zoom(direction);
    }
}

int main(int argc,char** argv)
{
    glutInit(&argc,argv);
    glutInitContextVersion(3,3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA);
    glutInitWindowSize(1280,800);
    const int window=glutCreateWindow("Dungeon & Stone | Sanctuary & Crystal Cave - Prototype 03");
    if (window<=0) return 1;
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental=GL_TRUE;
    const GLenum status=glewInit();
    if (status!=GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr<<"OpenGL 3.3 required. GLEW: "<<glewGetErrorString(status)<<'\n';
        glutDestroyWindow(window);
        return 1;
    }
    // Older GLEW may leave GL_INVALID_ENUM after probing a core context.
    while (glGetError()!=GL_NO_ERROR) {}
    renderer=std::make_unique<PrototypeRenderer>(1280,800);
    if (!renderer->Ready())
    {
        std::cerr<<"Renderer initialization failed. See shader diagnostics above.\n";
        renderer.reset();
        glutDestroyWindow(window);
        return 1;
    }
    world=std::make_unique<PrototypeWorld>(*renderer);
    glutDisplayFunc(Display);
    glutReshapeFunc(Reshape);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(SpecialKey);
    glutMouseWheelFunc(Wheel);
    glutCloseFunc(Release);
    glutIgnoreKeyRepeat(1);
    lastTick=std::chrono::steady_clock::now();
    glutTimerFunc(16,Tick,0);
    std::cout<<"WASD move | LEFT SHIFT run | E interact | J attack | wheel/+/- zoom\n"
             <<"1 absorb | Q goblin trap | C medicine | K remove essence near priest | T next month | R restart | H HUD\n"
             <<"F1 chunk grid | F2 atmosphere | ESC close\n"
             <<"F3 post FX | F4 bloom | F5 vignette | F6 edge blur | F7 environment\n"
             <<"F8 reload executable's Assets/Environment/environment.hdr | [/] exposure\n"
             <<"Prototype: barbarian sanctuary, plaza, floor 1 crystal cave; goblins only; 8% essence drop; in-memory session.\n"
             <<"Korean dialogue is authored. No AI service, save files, party AI or tax simulation.\n";
    glutMainLoop();
    // Normally Release has already been called by freeglut.
    Release();
    return 0;
}

