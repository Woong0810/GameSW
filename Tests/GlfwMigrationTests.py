"""Vendored provenance and MSBuild wiring checks. Never invokes a C/C++ build or game."""
from pathlib import Path
import ast
import hashlib
import json
import re
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
VENDOR = ROOT / 'ThirdParty/GLFW'
NS = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}


class GlfwMigrationTests(unittest.TestCase):
    def test_exact_official_package(self):
        report = json.loads((VENDOR/'source_manifest.json').read_text(encoding='utf-8'))
        self.assertEqual(report['version'], '3.5.1')
        self.assertEqual(report['archive_sha256'], 'ea79bc5feffc254c87291980c2d0bce9acebb68c4983b79f961dcd2cb8a611a0')
        self.assertEqual(report['file_count'], 353)
        files = {p.relative_to(VENDOR/'3.5.1').as_posix(): p for p in (VENDOR/'3.5.1').rglob('*') if p.is_file()}
        self.assertEqual(set(files), set(report['files']))
        for name, sha in report['files'].items():
            self.assertEqual(hashlib.sha256(files[name].read_bytes()).hexdigest(), sha, name)
        self.assertIn('LICENSE.md', files)
        self.assertIn('deps/tinycthread.c', files)
        self.assertIn('3.5.1/** -text', (ROOT/'.gitattributes').read_text())

    def test_project_configs_and_static_sources(self):
        project = ET.parse(VENDOR/'GLFW.vcxproj')
        upstream = (VENDOR/'3.5.1/src/CMakeLists.txt').read_text()
        expected = set('context init input monitor platform vulkan window egl_context osmesa_context null_init null_monitor null_window null_joystick win32_module win32_time win32_thread win32_init win32_joystick win32_monitor win32_window wgl_context'.split())
        sources = project.findall('.//m:ClCompile[@Include]', NS)
        self.assertEqual(len(sources), 21)
        self.assertEqual({Path(x.get('Include').replace('\\','/')).stem for x in sources}, expected)
        for x in sources:
            name = x.get('Include').replace('\\','/')
            self.assertTrue((VENDOR/name).is_file(), name)
            self.assertIn(Path(name).name, upstream)
        self.assertEqual({x.get('Include') for x in project.findall('.//m:ProjectConfiguration', NS)},
                         {f'{c}|{p}' for c in ['Debug','Release'] for p in ['Win32','x64']})
        self.assertEqual(project.find('.//m:ConfigurationType', NS).text, 'StaticLibrary')
        content=(VENDOR/'GLFW.vcxproj').read_text()
        self.assertIn('_GLFW_WIN32;', content)
        self.assertNotIn('GLFW_DLL', content)
        self.assertNotIn('GLFW_INCLUDE_NONE', content)
        self.assertNotIn('_GLFW_USE_CONFIG_H', content)
        self.assertIn('MultiThreadedDebugDLL', content)
        self.assertIn('MultiThreadedDLL', content)

    def test_application_solution_dependencies(self):
        game = ET.parse(ROOT/'SimpleGame/SimpleGame.vcxproj')
        ET.parse(ROOT/'SimpleGame/SimpleGame.vcxproj.filters')
        content = (ROOT/'SimpleGame/SimpleGame.vcxproj').read_text(encoding='utf-8-sig')
        self.assertNotIn('freeglut', content.lower())
        self.assertNotIn('glfw3.dll', content.lower())
        references=game.findall('.//m:ProjectReference',NS)
        self.assertEqual(len(references),1)
        self.assertTrue((ROOT/'SimpleGame'/references[0].get('Include').replace('\\','/')).is_file())
        self.assertEqual(references[0].find('m:LinkLibraryDependencies',NS).text,'true')
        self.assertIn('$(ProjectDir)..\\ThirdParty\\GLFW\\3.5.1\\include',content)
        self.assertIn('$(ProjectDir)Dependencies\\x64',content)
        self.assertIn('MultiThreadedDebugDLL', content)
        self.assertIn('MultiThreadedDLL', content)
        guid=references[0].find('m:Project',NS).text
        solution=(ROOT/'SimpleGame.sln').read_text(encoding='utf-8-sig')
        for config in ['Debug|x64','Debug|x86','Release|x64','Release|x86']:
            self.assertIn(f'{guid}.{config}.Build.0', solution)
        self.assertNotIn('C:\\Users\\',content)
        for platform in ['Win32','x64']:
            self.assertTrue((ROOT/f'SimpleGame/Dependencies/runtime/{platform}/glew32.dll').is_file())
            self.assertFalse((ROOT/f'SimpleGame/Dependencies/runtime/{platform}/freeglut.dll').exists())
        for name in ['freeglut.h','freeglut_std.h','freeglut_ext.h','glut.h','freeglut.lib','x64/freeglut.lib']:
            self.assertFalse((ROOT/'SimpleGame/Dependencies'/name).exists())

    def test_source_lifecycle_and_legacy_inspectors(self):
        source=(ROOT/'SimpleGame/SimpleGame.cpp').read_text(encoding='utf-8-sig')
        self.assertNotRegex(source,r'glut[A-Z]|GLUT_|Dependencies/wglew')
        self.assertLess(source.index('glfwMakeContextCurrent(window);',source.index('int main(')),source.index('glewInit()'))
        self.assertIn('GLFW_OPENGL_CORE_PROFILE',source)
        self.assertIn('GLFW_SAMPLES,0',source)
        self.assertIn('WindowLifetime lifetime;',source)
        self.assertIn('glfwSetWindowFocusCallback(window,Focus)',source)
        self.assertIn('glfwGetFramebufferSize(window,',source)
        for name in ['check_gear_attacks.py','check_inventory_status.py','check_player_mouse_movement.py']:
            text=(ROOT/'Tools/Hunyuan3D'/name).read_text(encoding='utf-8-sig')
            ast.parse(text)
            self.assertNotRegex(text,r'glut[A-Z]|GLUT_')


if __name__ == '__main__':
    unittest.main(verbosity=2)
