#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace
{
constexpr float TalkDistance = 3.5f;

const wchar_t *Role(NpcRole role)
{
    switch (role)
    {
    case NpcRole::Merchant:
        return L"상인";
    case NpcRole::Porter:
        return L"운반 인부";
    default:
        return L"주민";
    }
}

const wchar_t *Greeting(const NpcState &npc)
{
    if (npc.waiting)
        return L"앞이 조금 막혔군요. 길이 열리면 다시 가려고 합니다.";

    if (npc.activity == NpcActivity::Travelling)
        return L"지금 이동 중입니다. 무슨 일이신가요?";

    if (npc.activity == NpcActivity::Rest)
        return L"잠깐 쉬는 중입니다. 당신도 숨을 돌리고 가세요.";

    if (npc.activity == NpcActivity::Work)
    {
        switch (npc.role)
        {
        case NpcRole::Merchant:
            return L"어서 오세요. 오늘도 가게를 정리하고 있습니다.";
        case NpcRole::Porter:
            return L"짐을 옮기는 중입니다. 통로는 비워 주시면 고맙겠습니다.";
        default:
            return L"이 근처를 정리하고 있습니다. 필요한 일이 있나요?";
        }
    }

    return L"안녕하세요. 이 동네에는 처음 오셨나요?";
}

const wchar_t *Information(NpcRole role, int district)
{
    switch (role)
    {
    case NpcRole::Merchant:
        return L"마석을 스톤으로 바꾸려면 길드가 아니라 환전소를 찾아가세요.";
    case NpcRole::Porter:
        return L"다른 지역으로 가려면 공용 승강장을 찾아보세요. 마차가 대기하고 있습니다.";
    default:
        return district == 7 ? L"이곳은 7구역 라비기온입니다. 차원광장 주변에는 원정을 준비하는 탐험가들이 모이지요."
                             : L"이곳은 5구역 컴멜비입니다. 큰길 뒤편에도 상점과 여관이 많지요.";
    }
}
}

bool PrototypeWorld::CanTalkTo(const NpcState &npc) const
{
    const auto *actor = m_sceneGraph.Find(npc.actor);

    if (!m_districtWorld || m_observing || !ActorActive(m_playerActor) || !actor || !actor->Active() ||
        npc.block >= m_worldChunks.size() || !m_worldChunks[npc.block].active)
        return false;

    const auto target = actor->WorldTransform().position;

    if (std::hypot(target.x - m_player.x, target.z - m_player.z) > TalkDistance ||
        std::abs(target.y - m_player.y) > 1.5f)
        return false;

    return ClearInteractionPath({target.x, target.y, target.z});
}

bool PrototypeWorld::ClearInteractionPath(V target) const
{
    // Intersect the sight segment with each enabled oriented obstacle at chest height.
    for (const auto &obstacle : m_obstacles)
    {
        if (!obstacle.enabled || (std::max)(m_player.y, target.y) + 1.2f < obstacle.base.y ||
            (std::min)(m_player.y, target.y) + 1.2f > obstacle.base.y + obstacle.height)
            continue;

        const float c = std::cos(obstacle.angle), s = std::sin(obstacle.angle);
        const float dx = m_player.x - obstacle.base.x, dz = m_player.z - obstacle.base.z;
        const float tx = target.x - m_player.x, tz = target.z - m_player.z;
        const float start[] = {dx * c + dz * s, -dx * s + dz * c};
        const float delta[] = {tx * c + tz * s, -tx * s + tz * c};
        const float half[] = {obstacle.width * .5f, obstacle.depth * .5f};
        float enter = 0, leave = 1;

        for (int axis = 0; axis < 2 && enter <= leave; ++axis)
        {
            if (std::abs(delta[axis]) < .00001f)
            {
                if (std::abs(start[axis]) > half[axis])
                    enter = 2;
            }
            else
            {
                float a = (-half[axis] - start[axis]) / delta[axis];
                float b = (half[axis] - start[axis]) / delta[axis];
                if (a > b)
                    std::swap(a, b);

                enter = (std::max)(enter, a);
                leave = (std::min)(leave, b);
            }
        }

        if (enter <= leave)
            return false;
    }

    return true;
}

void PrototypeWorld::UpdateNpcInteraction()
{
    m_nearbyNpc = 0;
    float best = TalkDistance;
    bool partnerValid = false;

    for (const auto &npc : m_npcs)
    {
        if (!CanTalkTo(npc))
            continue;

        partnerValid |= npc.actor == m_dialogueNpc;
        const auto position = m_sceneGraph.Find(npc.actor)->WorldTransform().position;
        const float distance = std::hypot(position.x - m_player.x, position.z - m_player.z);

        if (distance <= best)
        {
            best = distance;
            m_nearbyNpc = npc.actor;
        }
    }

    if (m_dialogueNpc && !partnerValid)
        CloseNpcDialogue();
}

void PrototypeWorld::InteractNpc()
{
    UpdateNpcInteraction();
    const ActorId target = m_dialogueNpc ? m_dialogueNpc : m_nearbyNpc;
    const auto found =
        std::find_if(m_npcs.begin(), m_npcs.end(), [target](const NpcState &npc) { return npc.actor == target; });

    if (!target || found == m_npcs.end())
        return;

    if (!m_dialogueNpc)
    {
        m_dialogueNpc = target;
        m_dialoguePage = 0;
        m_dialogueRole = Role(found->role);
        m_dialogueText = Greeting(*found);
        found->moving = false;
        m_moving = false;
    }
    else if (++m_dialoguePage == 1)
        m_dialogueText = Information(found->role, m_activeDistrict);
    else
        CloseNpcDialogue();
}

void PrototypeWorld::CloseNpcDialogue()
{
    m_dialogueNpc = 0;
    m_dialoguePage = 0;
    m_dialogueRole.clear();
    m_dialogueText.clear();
}

void PrototypeWorld::AdjustPlayerSpeed(int direction)
{
    m_playerSpeedMultiplier = (std::clamp)(m_playerSpeedMultiplier + direction * .5f, .5f, 8.f);
}

void PrototypeWorld::TogglePlayerVisual()
{
    if (!m_renderer.TogglePlayerSprite())
    {
        m_systemMessages.Push(L"[플레이어] 스프라이트 로드 실패. 실행 폴더의 PNG·player.sprite·셰이더를 확인하세요.");
        return;
    }

    m_systemMessages.Push(m_renderer.PlayerSpriteEnabled()
                              ? L"[플레이어] 픽셀 v006 · 한 방향 시안 · 대기/통합 이동 · 도끼 포함"
                              : L"[플레이어] 기존 3D 모델 · 독립 도끼 · 걷기/달리기");
}

void PrototypeWorld::DrawInteractionHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    std::wostringstream speed;
    speed << L"이동속도 " << std::fixed << std::setprecision(1) << m_playerSpeedMultiplier
          << L"배 · -/+ 조절 (달리기에도 적용)";
    m_renderer.Rect(20 * u, 134 * u, 440 * u, 28 * u, {.04f, .06f, .08f, .9f});
    m_renderer.Text(32 * u, 138 * u, speed.str(), {.9f, .85f, .7f, 1}, 13 * u, 416 * u);
    if (m_showHud)
    {
        m_renderer.Rect(20 * u, 164 * u, 440 * u, 24 * u, {.04f, .06f, .08f, .9f});
        m_renderer.Text(32 * u, 168 * u,
                        m_renderer.PlayerSpriteEnabled() ? L"O 픽셀 / 3D 비교 · 현재 픽셀 v006 (한 방향)"
                                                         : L"O 픽셀 / 3D 비교 · 현재 기존 3D",
                        {.9f, .85f, .7f, 1}, 12 * u, 416 * u);
    }

    if (m_dialogueNpc)
    {
        const float y = h - 280 * u;
        m_renderer.Rect(24 * u, y, w - 48 * u, 112 * u, {.035f, .045f, .06f, .97f});
        m_renderer.Text(40 * u, y + 10 * u, m_dialogueRole, {1, .8f, .45f, 1}, 19 * u, w - 80 * u);
        m_renderer.Text(40 * u, y + 42 * u, m_dialogueText, {.95f, .93f, .86f, 1}, 17 * u, w - 80 * u);
        m_renderer.Text(40 * u, y + 80 * u, m_dialoguePage ? L"F 대화 종료" : L"F 다음 대사", {.7f, .8f, .8f, 1},
                        14 * u, w - 80 * u);
    }
    else if (CanEnterDimensionPortal())
    {
        m_renderer.Rect(24 * u, h - 220 * u, w - 48 * u, 40 * u, {.035f, .07f, .11f, .96f});
        m_renderer.Text(40 * u, h - 213 * u, L"F 수정동굴 진입", {.55f, .82f, 1, 1}, 18 * u, w - 80 * u);
    }
    else if (m_nearbyNpc && NearbyTransport() < 0 && m_transportMenu < 0 && !NearExchange() && !m_inventoryOpen)
    {
        const auto *actor = m_sceneGraph.Find(m_nearbyNpc);
        if (!actor)
            return;

        const auto position = actor->WorldTransform().Apply({0, 2.5f, 0});
        const auto screen = Project({position.x, position.y, position.z});
        m_renderer.Text(screen.x - 45 * u, screen.y, L"F 말 걸기", {1, .85f, .4f, 1}, 17 * u, 130 * u);
    }
}
