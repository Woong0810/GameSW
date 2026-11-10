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

struct SpeechVariants
{
    const wchar_t *common;
    const wchar_t *soft;
    const wchar_t *barbarian;
    const wchar_t *softBarbarian;
};

const wchar_t *Speech(const NpcState &npc, SpeechVariants lines)
{
    if (npc.race == NpcRace::Barbarian)
        return npc.female ? lines.softBarbarian : lines.barbarian;
    return npc.female ? lines.soft : lines.common;
}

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
        return Speech(npc, {L"재료를 살피고 있었네. 무슨 일인가?", L"재료를 살피고 있었어. 무슨 일이야?",
                            L"재료 좀 보고 있었다. 무슨 일이냐?", L"재료 좀 보고 있었어. 무슨 일이야?"});
    if (npc.waiting)
        return Speech(npc, {L"잠깐 돌아갈 길을 보고 있었네.", L"잠깐 돌아갈 길을 보고 있었어.",
                            L"어디로 돌아갈지 보고 있었다.", L"잠깐 길을 보고 있었어."});

    if (npc.activity == NpcActivity::Chatting)
        return Speech(npc, {L"이웃과 얘기하던 참이네. 무슨 일인가?", L"이웃과 얘기하던 참이야. 무슨 일이야?",
                            L"이웃과 얘기 좀 하고 있었다. 무슨 일이냐?", L"이웃과 얘기하던 참이야. 무슨 일이야?"});

    if (npc.activity == NpcActivity::Browsing)
        return Speech(npc, {L"잠깐 둘러보던 참이네.", L"잠깐 둘러보고 있었어.",
                            L"뭐가 있나 보고 있었다.", L"뭐가 있나 잠깐 보고 있었어."});

    if (npc.activity == NpcActivity::Travelling)
        return Speech(npc, {L"지나가던 길이네. 무슨 일인가?", L"지나가던 길이야. 무슨 일이야?",
                            L"가는 길이다. 할 말 있냐?", L"지나가던 길이야. 할 말 있으면 해."});

    if (npc.activity == NpcActivity::Rest)
        return Speech(npc, {L"숨을 돌리던 참이네. 자네도 쉬어 가게.", L"잠깐 쉬고 있었어. 너도 좀 쉬어 가.",
                            L"하하, 너도 좀 쉬어! 쉬어야 또 뛰지.", L"너도 앉아. 숨 좀 돌리고 가자."});

    if (npc.activity == NpcActivity::Work)
    {
        if (npc.occupation == NpcOccupation::Merchant)
            return npc.female ? L"찾는 게 있으면 말해 줘. 같이 찾아보자." : L"뭘 찾고 있나? 천천히 둘러보게.";
        if (npc.occupation == NpcOccupation::Blacksmith)
            return npc.female ? L"손볼 장비가 있으면 보여 줘. 어디가 상했는지 볼게." : L"손볼 장비가 있나? 이리 가져와 보게.";
        return Speech(npc, {L"일하던 참이네. 뭘 도와주면 되겠나?", L"일하던 참이야. 뭘 도와줄까?",
                            L"일 좀 하고 있었다. 뭐가 필요하냐?", L"일하고 있었어. 뭐가 필요해?"});
    }

    return Speech(npc, {L"반갑네. 이 동네엔 처음인가?", L"반가워. 이 동네엔 처음이야?",
                        L"하하, 처음 보는 얼굴이군! 처음 왔냐?", L"반가워! 이 동네엔 처음 왔어?"});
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

const wchar_t *CaveGreeting(const NpcState &npc)
{
    switch (npc.personality)
    {
    case NpcPersonality::Bold:
        return Speech(npc, {L"이런 데서 사람을 다 만나는군. 잠깐 쉬어 가게.", L"이런 데서 만나니 반갑네. 잠깐 쉬어 가.",
                            L"하하! 여기서 사람을 다 만나네. 이리 와서 좀 쉬어!", L"반갑다! 이리 와. 잠깐 쉬었다 가."});
    case NpcPersonality::Loyal:
        return Speech(npc, {L"함께 갈 동료를 기다리고 있네. 자네도 무사히 돌아가게.", L"같이 갈 동료를 기다리고 있어. 너도 무사히 돌아가.",
                            L"같이 갈 녀석을 기다리고 있다. 너도 무사히 돌아가라!", L"같이 갈 동료를 기다려. 너도 몸 성히 돌아가."});
    case NpcPersonality::Proud:
        return Speech(npc, {L"이 정도 미궁쯤이야. 잠깐 숨을 고르는 것뿐일세.", L"이 정도는 거뜬해. 잠깐 숨만 돌리는 거야.",
                            L"이 정도로 지칠 내가 아니다! 숨만 좀 돌리고 있어.", L"이 정도야 거뜬하지. 숨만 좀 돌리고 있어."});
    case NpcPersonality::Practical:
        return Speech(npc, {L"장비를 점검하던 참이네. 안쪽으로 가기 전에 손봐 둬야지.", L"장비를 살피던 참이야. 안쪽으로 가기 전에 손봐 두려고.",
                            L"장비를 손보고 있다. 안쪽에서도 한바탕 싸워야지!", L"안으로 더 들어가기 전에 장비를 손보고 있어."});
    default:
        return Speech(npc, {L"여기서 잠깐 숨을 돌리고 있네. 오는 길에 별일은 없었나?", L"여기서 잠깐 쉬고 있었어. 오는 길은 괜찮았어?",
                            L"잠깐 쉬는 중이다. 오는 길에 뭐라도 만났냐?", L"잠깐 쉬고 있었어. 오는 길에 뭐라도 만났어?"});
    }
}
}

const wchar_t *PrototypeWorld::NightSpeech(const NpcState &npc, NightLine line)
{
    switch (line)
    {
    case NightLine::Reassurance:
        return Speech(npc, {L"이번에는 내 몫의 잠을 끝까지 지켜 주게.", L"이번엔 내 몫의 잠을 끝까지 지켜 줘.",
                            L"이번엔 내 몫의 잠을 끝까지 지켜라. 약속해!", L"이번엔 내가 다 잘 때까지 꼭 지켜 줘."});
    case NightLine::Resting:
        return Speech(npc, {L"아직 교대할 때가 아닐세.", L"아직 교대할 때가 아니야. 조금만 더 기다려 줘.",
                            L"아직 교대할 때가 아니다. 조금 더 버텨!", L"아직 교대할 때가 아니야. 조금만 더 버티자."});
    case NightLine::RestOffer:
        return Speech(npc, {L"여기서 한숨 돌릴까?", L"여기서 잠깐 눈 좀 붙일까?",
                            L"좋아! 여기서 한숨 자고 가자.", L"여기서 한숨 자고 갈까?"});
    case NightLine::RefusalCooldown:
        return Speech(npc, {L"아직 자네에게 등을 맡길 마음은 없네.", L"아직은 네게 등을 맡기기 어려워.",
                            L"아직 네게 등을 맡길 생각은 없다.", L"아직은 네게 등을 맡길 마음이 없어."});
    case NightLine::ProposalTerms:
        return Speech(npc, {L"두 시간씩 번갈아 경계하지. 서로 두 번씩 자면 헤어지는 걸세.",
                            L"두 시간씩 번갈아 망을 보자. 우리 둘 다 두 번씩 자고 나면 각자 가는 거야.",
                            L"두 시간씩 돌아가며 망을 봐! 둘 다 두 번씩 자면 각자 간다.",
                            L"두 시간씩 번갈아 망을 보자. 둘 다 두 번씩 자고 나면 각자 가면 돼."});
    case NightLine::Refused:
        return Speech(npc, {L"지금은 자네에게 등을 맡기기 어렵겠네. 이번엔 사양하지.", L"미안해. 지금은 네게 등을 맡기기 어려워.",
                            L"싫다. 지금은 네게 등을 맡길 수 없어.", L"이번엔 어려워. 아직 네게 등을 맡길 수 없어."});
    case NightLine::Accepted:
        return Speech(npc, {L"좋네. 서로 등을 맡기는 걸세. 쉴 자리를 찾고 다시 얘기하지.",
                            L"좋아. 서로 잘 지켜 주자. 쉴 자리를 찾으면 얘기해 줘.",
                            L"좋다! 내 차례엔 내가 확실히 지켜 주마. 먼저 쉴 곳을 찾아라.",
                            L"좋아. 내 차례엔 확실히 지켜 줄게. 쉴 자리를 찾으면 불러."});
    case NightLine::ConfirmEnd:
        return Speech(npc, {L"여기서 각자 갈 길을 가겠다는 건가?", L"그럼 여기서 헤어지는 거야?",
                            L"여기서 끝내자고? 정말이냐?", L"여기서 각자 갈까? 네가 원한다면 그렇게 하자."});
    }
    return L"";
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
                m_dialogueText=NightSpeech(explorer->profile, m_night.awaitingAgreement ? NightLine::Reassurance :
                    m_night.rest ? NightLine::Resting : NightLine::RestOffer);
            else if (m_gameMinutes<explorer->relation.rejectedUntil)
                m_dialogueText=NightSpeech(explorer->profile, NightLine::RefusalCooldown);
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
    speed << L"플레이어 이동속도 " << std::fixed << std::setprecision(1) << m_playerSpeedMultiplier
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
        const std::wstring role = !m_crystalCave && m_dialoguePage ? L"인물 정보 · " + m_dialogueRole : m_dialogueRole;
        m_renderer.Text(inset,y+35*u,role,{1,.8f,.45f,1},17*u,w-2*inset);
        m_renderer.Text(inset,y+60*u,m_dialogueText,{.95f,.93f,.86f,1},16*u,w-2*inset);
        if (m_crystalCave) DrawNightDialogue(u,y);
        else m_renderer.Text(inset,y+125*u,m_dialoguePage ? L"F / Esc 닫기" : L"F 인물 정보 · Esc 닫기",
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
