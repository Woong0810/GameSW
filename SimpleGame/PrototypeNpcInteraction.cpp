#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace
{
constexpr float TalkDistance = 3.5f;

std::wstring Profile(const NpcState &npc)
{
    std::wstring text = npc.name + L" · " + NpcAncestryName(npc.appearance) + L" · " +
                        (npc.citizen ? L"시민" : L"비시민") + L" / " + NpcSocialClassName(npc.socialClass) +
                        L" · " + NpcOccupationDetails(npc.occupation).name;
    if (npc.combatRole != NpcCombatRole::None)
        text += std::wstring(L" · ") + NpcCombatRoleName(npc.combatRole);
    if (npc.training == NpcTraining::Arcane)
        text += L" · 마법 수련";
    else if (npc.training == NpcTraining::Divine)
        text += L" · 신성 수련";
    return text;
}

std::wstring Greeting(const NpcState &npc)
{
    if (npc.occupation == NpcOccupation::Alchemist)
        return NpcOccupationDetails(npc.occupation).information;
    if (npc.waiting)
        return L"잠깐 돌아갈 길을 살펴보고 있습니다.";

    if (npc.activity == NpcActivity::Chatting)
        return L"이웃과 이야기를 나누고 있었습니다. 무슨 일이신가요?";

    if (npc.activity == NpcActivity::Browsing)
        return std::wstring(L"지금은 ") + NpcVisitName(npc.visiting) + L" 중입니다.";

    if (npc.activity == NpcActivity::Travelling)
        return L"지금 이동 중입니다. 무슨 일이신가요?";

    if (npc.activity == NpcActivity::Rest)
        return L"잠깐 쉬는 중입니다. 당신도 숨을 돌리고 가세요.";

    if (npc.activity == NpcActivity::Work)
        return std::wstring(L"지금은 ") + NpcOccupationDetails(npc.occupation).workAction + L" 중입니다. 무슨 일이신가요?";

    return L"안녕하세요. 이 동네에는 처음 오셨나요?";
}

std::wstring Information(const NpcState &npc)
{
    const std::wstring disposition = std::wstring(L"\n성격: ") + NpcPersonalityName(npc.personality) +
        L" · 관심사: " + NpcInterestName(npc.interest);
    if (NpcOccupationIsStationary(npc.occupation))
        return std::wstring(NpcOccupationDetails(npc.occupation).information) + disposition +
               L"\n고정 시설 NPC · 출퇴근·휴식 이동 없음";
    if (npc.autonomous)
        return std::wstring(NpcOccupationDetails(npc.occupation).information) + disposition +
               L"\n종족·직업에 맞춰 거리 이동·시설 방문·짧은 잡담을 합니다.";
    std::wostringstream text;
    const auto time = [&](int minutes) {
        text << std::setfill(L'0') << std::setw(2) << minutes / 60 << L":" << std::setw(2) << minutes % 60;
    };
    text << NpcOccupationDetails(npc.occupation).information
         << (npc.occupation == NpcOccupation::None ? L"\n외출 출발 " : L"\n출근 ");
    time(npc.schedule.leaveHome);
    text << L" · 휴식 출발 ";
    time(npc.schedule.leaveWork);
    text << L" · 귀가 출발 ";
    time(npc.schedule.returnHome);
    return text.str();
}

std::wstring CaveGreeting(const NpcState &npc)
{
    switch (npc.personality)
    {
    case NpcPersonality::Bold: return L"하하! 여기서 만나다니 반갑군. 잠깐 쉬었다 가게.";
    case NpcPersonality::Loyal: return L"함께할 동료를 기다리고 있네. 자네도 무사히 돌아오게.";
    case NpcPersonality::Proud: return L"내 실력이 궁금한가? 지금은 잠깐 쉬고 있는 중이다.";
    case NpcPersonality::Practical: return L"다음 탐사를 준비하고 있습니다. 장비를 점검할 시간도 필요하죠.";
    default: return L"여기서 잠깐 쉬고 있습니다. 주변은 살펴보고 오셨나요?";
    }
}
}

bool PrototypeWorld::CanTalkTo(const NpcState &npc) const
{
    const auto *actor = m_sceneGraph.Find(npc.actor);

    if ((!m_districtWorld && !m_crystalCave) || m_observing || !ActorActive(m_playerActor) || !actor || !actor->Active())
        return false;
    if (!m_crystalCave && (npc.block >= m_worldChunks.size() || !m_worldChunks[npc.block].active)) return false;

    const auto target = actor->WorldTransform().position;

    if (std::hypot(target.x - m_player.x, target.z - m_player.z) > TalkDistance ||
        std::abs(target.y - m_player.y) > 1.5f)
        return false;

    if (m_crystalCave)
        return m_cavePlayerHp>0 && !m_inventoryOpen && !m_caveMapOpen && !m_inventory.Stamina().Sleeping() &&
            m_caveLayout.ClearSight({m_player.x,m_player.z},{target.x,target.z});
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

    if (m_crystalCave)
        for (const auto &explorer:m_caveExplorers)
        {
            const auto &npc=explorer.profile;
            if (explorer.hp<=0 || explorer.hostile || explorer.stamina.Sleeping() || !CanTalkTo(npc)) continue;
            partnerValid|=npc.actor==m_dialogueNpc;
            const float distance=std::hypot(explorer.position.x-m_player.x,explorer.position.z-m_player.z);
            if (distance<=best) { best=distance; m_nearbyNpc=npc.actor; }
        }

    if (m_dialogueNpc && !partnerValid)
        CloseNpcDialogue();
}

void PrototypeWorld::InteractNpc()
{
    UpdateNpcInteraction();
    const ActorId target = m_dialogueNpc ? m_dialogueNpc : m_nearbyNpc;
    if (m_crystalCave)
    {
        const auto explorer=std::find_if(m_caveExplorers.begin(),m_caveExplorers.end(),[&](const CaveExplorer &npc) {
            return npc.profile.actor==target && npc.hp>0 && !npc.hostile && !npc.stamina.Sleeping();
        });
        if (!target || explorer==m_caveExplorers.end() || !CanTalkTo(explorer->profile)) return;
        if (!m_dialogueNpc)
        {
            m_dialogueNpc=target;
            m_dialoguePage=0;
            m_nightDialogueStep=NightDialogueStep::Choices;
            m_dialogueRole=Profile(explorer->profile);
            m_dialogueRole+=std::wstring(L" · 관계: ")+(explorer->relation.affection<-20 ? L"경계" :
                explorer->relation.trust>=60 ? L"신뢰" : explorer->relation.affection>=20 ? L"우호" : L"보통");
            if (explorer->profile.identity==m_night.identity)
                m_dialogueText=m_night.awaitingAgreement ? L"이번에는 내 수면 시간을 확실히 보장해 주게." :
                    m_night.rest ? L"아직 교대가 끝나지 않았네." : L"여기서 한숨 돌릴까?";
            else if (m_gameMinutes<explorer->relation.rejectedUntil)
                m_dialogueText=L"아직 자네에게 등을 맡길 마음은 없네.";
            else
                m_dialogueText=CaveGreeting(explorer->profile);
            NightDialogueHelp(*explorer);
            explorer->profile.yaw=std::atan2(explorer->position.x-m_player.x,m_player.z-explorer->position.z);
            CancelPlayerAttack();
            m_moving=false;
        }
        else CloseNpcDialogue();
        return;
    }
    const auto found =
        std::find_if(m_npcs.begin(), m_npcs.end(), [target](const NpcState &npc) { return npc.actor == target; });

    if (!target || found == m_npcs.end())
        return;

    if (!m_dialogueNpc)
    {
        if (found->occupation == NpcOccupation::GuildClerk && m_worldHistory.ReportToGuild(m_monitorClock))
            m_systemMessages.Push(L"[명성] 전과 보고 완료 · 바바리안의 업적 소식이 도시로 전해집니다.");
        if (found->socialPartner)
        {
            const auto partner = std::find_if(m_npcs.begin(), m_npcs.end(), [&](const NpcState &npc) {
                return npc.actor == found->socialPartner;
            });
            if (partner != m_npcs.end() && partner->socialPartner == found->actor)
                NpcSimulation::EndChat(*partner);
            NpcSimulation::EndChat(*found);
        }
        m_dialogueNpc = target;
        m_dialoguePage = 0;
        m_dialogueRole = Profile(*found);
        if (found->shop != ShopKind::None)
            m_dialogueRole += std::wstring(L" · ") + ShopName(found->shop);
        m_dialogueText = Greeting(*found);
        m_townService = found->occupation == NpcOccupation::Merchant ? TownService::Shop
                        : found->occupation == NpcOccupation::Blacksmith ? TownService::Repair : TownService::None;
        m_serviceSelection = -1;
        m_serviceShop = found->shop;
        m_servicePage = 0;
        m_serviceInstance = 0;
        m_serviceSelling = false;
        m_serviceResult.clear();
        if (m_townService != TownService::None)
        {
            m_inventoryOpen = m_exchangeOpen = false;
            m_statusGroup = -1;
            m_statusScroll = 0;
            m_inventoryPage = 0;
        }
        CancelPlayerAttack();
        found->moving = false;
        m_moving = false;
    }
    else if (++m_dialoguePage == 1)
        m_dialogueText = Information(*found);
    else
        CloseNpcDialogue();
}

void PrototypeWorld::CloseNpcDialogue()
{
    m_dialogueNpc = 0;
    m_nightDialogueStep=NightDialogueStep::Choices;
    m_dialoguePage = 0;
    m_dialogueRole.clear();
    m_dialogueText.clear();
    m_townService = TownService::None;
    m_serviceShop = ShopKind::None;
    m_serviceSelection = -1;
    m_servicePage = 0;
    m_serviceInstance = 0;
    m_serviceSelling = false;
    m_serviceResult.clear();
}

void PrototypeWorld::AdjustPlayerSpeed(int direction)
{
    m_playerSpeedMultiplier = (std::clamp)(m_playerSpeedMultiplier + direction * .5f, .5f, 8.f);
}

void PrototypeWorld::DrawInteractionHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    std::wostringstream speed;
    speed << L"이동속도 " << std::fixed << std::setprecision(1) << m_playerSpeedMultiplier
          << L"배 · -/+ 조절 (달리기에도 적용)";
    if (!m_crystalCave)
    {
        m_renderer.Rect(20 * u, 134 * u, 440 * u, 28 * u, {.04f, .06f, .08f, .9f});
        m_renderer.Text(32 * u, 138 * u, speed.str(), {.9f, .85f, .7f, 1}, 13 * u, 416 * u);
    }

    if (m_dialogueNpc)
    {
        const float x = InteractionHud::DialogueX*u, inset=InteractionHud::DialogueInset*u;
        const float y = h-(InteractionHud::DialogueBottom+InteractionHud::DialogueHeight)*u;
        if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_dialogue_panel,x,y,w-2*x,InteractionHud::DialogueHeight*u,u))
            m_renderer.Rect(x,y,w-2*x,InteractionHud::DialogueHeight*u,{.035f,.045f,.06f,.97f});
        m_renderer.Text(inset,y+35*u,m_dialogueRole,{1,.8f,.45f,1},17*u,w-2*inset);
        m_renderer.Text(inset,y+60*u,m_dialogueText,{.95f,.93f,.86f,1},16*u,w-2*inset);
        if (m_crystalCave) DrawNightDialogue(u,y);
        else m_renderer.Text(inset,y+125*u,m_dialoguePage ? L"F / Esc 대화 종료" : L"F 다음 대사 · Esc 닫기",
                             {.7f,.8f,.8f,1},13*u,w-2*inset);
    }
    else if (CanEnterDimensionPortal())
    {
        m_renderer.Rect(24 * u, h - 220 * u, w - 48 * u, 40 * u, {.035f, .07f, .11f, .96f});
        UiAssets::Draw(m_renderer,UiAssets::Asset::ui_interaction_keycap,24*u,h-220*u,40*u,40*u,u);
        m_renderer.Text(38*u,h-213*u,L"F",{.9f,.9f,.85f,1},18*u,20*u);
        m_renderer.Text(72 * u, h - 213 * u, L"수정동굴 진입", {.55f, .82f, 1, 1}, 18 * u, w - 104 * u);
    }
    else if (m_nearbyNpc && NearbyTransport() < 0 && m_transportMenu < 0 && !NearExchange() && !m_inventoryOpen)
    {
        const auto *actor = m_sceneGraph.Find(m_nearbyNpc);
        if (!actor)
            return;

        if (m_crystalCave)
        {
            const auto npc=std::find_if(m_caveExplorers.begin(),m_caveExplorers.end(),[&](const CaveExplorer &entry) {
                return entry.profile.actor==m_nearbyNpc;
            });
            if (npc==m_caveExplorers.end()) return;
            const auto screen=Project({npc->position.x,npc->position.y+NpcHeight(npc->profile.appearance)+.25f,npc->position.z});
            m_renderer.Text(screen.x-45*u,screen.y+18*u,L"F 말 걸기",{1,.85f,.4f,1},17*u,260*u);
            return;
        }

        const auto position = actor->WorldTransform().Apply({0, 2.5f, 0});
        const auto screen = Project({position.x, position.y, position.z});
        const auto npc = std::find_if(m_npcs.begin(), m_npcs.end(),
                                     [&](const NpcState &entry) { return entry.actor == m_nearbyNpc; });
        const std::wstring prompt = npc != m_npcs.end() && npc->occupation == NpcOccupation::Merchant
                                   ? std::wstring(L"F ") + ShopName(npc->shop) + L" 거래"
                               : npc != m_npcs.end() && npc->occupation == NpcOccupation::Blacksmith ? L"F 장비 수리"
                               : L"F 말 걸기";
        m_renderer.Text(screen.x - 45 * u, screen.y, prompt, {1, .85f, .4f, 1}, 17 * u, 260 * u);
    }
}
