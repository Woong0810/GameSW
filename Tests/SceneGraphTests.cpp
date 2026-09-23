#include "../SimpleGame/SceneGraph.h"
#include <cmath>
#include <limits>
#include <stdexcept>

static void Check(bool condition)
{
    if (!condition)
        throw std::runtime_error("Scene graph regression");
}

static bool Near(float a, float b)
{
    return std::abs(a - b) < .0001f;
}

int main()
{
    SceneGraph graph;
    const auto root = graph.Create("root"), child = graph.Create("child", root);
    const auto grandchild = graph.Create("grandchild", child), sibling = graph.Create("sibling", root);
    graph.SetLocalTransform(root, {{10, 3, 0}, 1.57079632679f, 2});
    graph.SetLocalTransform(child, {{2, 0, 0}, 0, 1});
    graph.SetLocalTransform(grandchild, {{1, 0, 1}, 0, 1});
    graph.Update();
    auto position = graph.Find(grandchild)->WorldTransform().position;
    Check(Near(position.x, 8) && Near(position.y, 3) && Near(position.z, 6));
    const auto local = graph.Find(root)->WorldTransform().Inverse(position);
    Check(Near(local.x, 3) && Near(local.y, 0) && Near(local.z, 1));
    const auto revision = graph.Find(grandchild)->Revision();
    graph.Update();
    Check(graph.Find(grandchild)->Revision() == revision);
    graph.SetLocalTransform(sibling, {{1, 0, 0}, 0, 1});
    graph.Update();
    Check(graph.Find(grandchild)->Revision() == revision);
    graph.SetEnabled(child, false);
    graph.Update();
    Check(!graph.Find(grandchild)->Active() && graph.Find(sibling)->Active());
    graph.SetEnabled(child, true);
    graph.Update();
    Check(graph.Find(grandchild)->Active());
    bool rejected = false;
    try
    {
        graph.Reparent(root, grandchild);
    }
    catch (const std::invalid_argument &)
    {
        rejected = true;
    }

    Check(rejected && graph.Find(root)->Parent() == 0);
    rejected = false;
    try
    {
        graph.SetLocalTransform(child, {{}, 0, 0});
    }
    catch (const std::invalid_argument &)
    {
        rejected = true;
    }

    Check(rejected);
    rejected = false;
    try
    {
        graph.SetLocalTransform(child, {{}, std::numeric_limits<float>::quiet_NaN(), 1});
    }
    catch (const std::invalid_argument &)
    {
        rejected = true;
    }

    Check(rejected);
    graph.Reparent(grandchild, root);
    graph.Update();
    position = graph.Find(grandchild)->WorldTransform().position;
    Check(Near(position.x, 8) && Near(position.z, 2));
    graph.Remove(child);
    Check(!graph.Find(child) && graph.Find(grandchild));
    graph.Remove(root);
    Check(!graph.Find(grandchild) && !graph.Find(sibling));
    graph.Clear();
    Check(graph.Create("new") > sibling);
}
