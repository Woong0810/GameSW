#include "stdafx.h"
#include "PrototypeWorld.h"
#include "TownHospitality.h"
#include "UiAssets.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace
{
InventoryUi::Rect PartyButton(float scale, float panelY, int column, float top)
{
    using namespace InteractionHud;
    return {(DialogueInset+column*(ChoiceWidth+ChoiceGap))*scale, panelY+top*scale,
        ChoiceWidth*scale, ChoiceHeight*scale};
}

auto SelectedMember(std::vector<NpcState> &members, uint64_t identity)
{
    return std::find_if(members.begin(), members.end(),
        [identity](const NpcState &npc) { return npc.identity == identity; });
}
}

void PrototypeWorld::OpenGuildParty(const NpcState &clerk)
{
    m_guildPartyDialogue = true;
    m_dialogueText = clerk.female ? L"함께 갈 분을 고르세요. 출발 전에 여기서 결속을 맺을 수 있어요."
        : L"함께 갈 탐험가를 고르시오. 출발 전에 여기서 결속을 맺을 수 있소.";
    m_guildPartyCandidates = m_guildPartyMembers;
    std::vector<const NpcState *> applicants;
    std::unordered_set<uint64_t> listed;
    unsigned refused = 0;
    for (const auto &member : m_guildPartyMembers) listed.insert(member.identity);
    for (const auto &npc : m_npcs)
    {
        if (npc.occupation != NpcOccupation::Explorer || !npc.identity) continue;
        if (listed.count(npc.identity)) continue;
        const auto memory = m_caveExplorerMemory.find(npc.identity);
        if (memory != m_caveExplorerMemory.end() &&
            (memory->second.hp <= 0 || memory->second.relation.affection < -20)) continue;
        const int standing = m_npcSocial.PlayerStanding(npc,m_monitorClock);
        const bool wary = npc.personality == NpcPersonality::Cautious || npc.personality == NpcPersonality::Suspicious ||
            npc.personality == NpcPersonality::Loyal;
        if (wary && (standing < 0 || m_worldHistory.Infamy() >= WorldHistory::KnownInfamy))
        {
            ++refused;
            continue;
        }
        if (listed.insert(npc.identity).second) applicants.push_back(&npc);
    }
    const auto distance = [&](const NpcState &npc) {
        return std::hypot(npc.position.x-clerk.position.x, npc.position.z-clerk.position.z);
    };
    const auto count = (std::min)(GuildCompanionLimit-m_guildPartyCandidates.size(), applicants.size());
    std::partial_sort(applicants.begin(), applicants.begin()+count, applicants.end(),
        [&](const NpcState *a, const NpcState *b) {
            const int left = m_npcSocial.PlayerStanding(*a,m_monitorClock), right = m_npcSocial.PlayerStanding(*b,m_monitorClock);
            if (left != right) return left > right;
            const float da = distance(*a), db = distance(*b);
            return da == db ? a->identity < b->identity : da < db;
        });
    for (size_t i = 0; i < count; ++i)
        m_guildPartyCandidates.push_back(*applicants[i]);
    if (refused)
        m_systemMessages.Push(L"[파티] 미궁에서 있었던 일 때문에 동행을 꺼리는 탐험가가 있습니다.",SystemMessageKind::Status);
}

bool PrototypeWorld::GuildPartyKey(unsigned char key)
{
    if (!m_guildPartyDialogue || !m_dialogueNpc || m_crystalCave) return false;
    if (key == 27 || key == '\t')
        CloseNpcDialogue();
    else if (key == '0' && !m_guildPartyMembers.empty())
    {
        const bool paid = GuildBondActive();
        m_guildBondUntil = -1;
        m_guildPartyMembers.clear();
        m_guildCastGlow = 0;
        m_systemMessages.Push(paid ? L"[파티] 파티를 해산했습니다. 결속 수수료는 반환되지 않습니다." :
            L"[파티] 파티를 해산했습니다.");
    }
    else if (!GuildBondActive() && key >= '1' && static_cast<size_t>(key-'1') < m_guildPartyCandidates.size())
    {
        const auto &candidate = m_guildPartyCandidates[key-'1'];
        const auto member = SelectedMember(m_guildPartyMembers, candidate.identity);
        if (member == m_guildPartyMembers.end()) m_guildPartyMembers.push_back(candidate);
        else m_guildPartyMembers.erase(member);
    }
    else if (!GuildBondActive() && key == 'f' && !m_guildPartyMembers.empty())
    {
        const auto fee = GuildBondPricePerExplorer * static_cast<StoneAmount>(1+m_guildPartyMembers.size());
        if (!m_inventory.Spend(fee))
            m_systemMessages.Push(L"[결속] 수수료 " + std::to_wstring(fee) + L"스톤이 필요합니다.", SystemMessageKind::Status);
        else
        {
            m_guildBondUntil = m_gameMinutes + TownHospitality::MinutesPerDay;
            m_guildCastGlow = .8f;
            m_systemMessages.Push(L"[결속] 수정구의 녹빛이 파티원에게 스며듭니다. " +
                TownHospitality::DateTime(m_guildBondUntil) + L"까지 함께 입장할 수 있습니다. -" +
                std::to_wstring(fee) + L"스톤", SystemMessageKind::Loss);
        }
    }
    return true;
}

bool PrototypeWorld::GuildPartyClick(int x, int y)
{
    if (!m_guildPartyDialogue || !m_dialogueNpc || m_crystalCave) return false;
    const float scale = (std::min)(m_renderer.Width()/1280.f, m_renderer.Height()/800.f);
    const float panel = m_renderer.Height()-(InteractionHud::DialogueBottom+InteractionHud::DialogueHeight)*scale;
    const auto hit = [&](int col, float top) { return PartyButton(scale,panel,col,top).Contains(float(x),float(y)); };
    if (hit(3,114)) return GuildPartyKey(27);
    if (hit(1,114)) return GuildPartyKey('0');
    if (hit(0,114)) return GuildPartyKey('f');
    for (size_t i = 0; i < m_guildPartyCandidates.size(); ++i)
        if (hit(static_cast<int>(i),84)) return GuildPartyKey(static_cast<unsigned char>('1'+i));
    return true;
}

void PrototypeWorld::DrawGuildPartyDialogue(float scale, float panelY)
{
    const bool bound = GuildBondActive();
    const auto button = [&](int col, float top, const std::wstring &label, bool enabled, bool selected = false) {
        const auto box = PartyButton(scale,panelY,col,top);
        const auto asset = enabled ? (selected ? UiAssets::Asset::ui_button_pressed : UiAssets::Asset::ui_button_normal)
                                   : UiAssets::Asset::ui_button_disabled;
        if (!UiAssets::Draw(m_renderer,asset,box.x,box.y,box.w,box.h,scale))
            m_renderer.Rect(box.x,box.y,box.w,box.h,{.12f,.17f,.17f,1});
        m_renderer.Text(box.x+10*scale, box.y+5*scale, label,
            selected ? Color{.65f,1,.75f,1} : enabled ? Color{.98f,.87f,.65f,1} : Color{.70f,.73f,.73f,1},
            13*scale,box.w-20*scale);
    };
    for (size_t i = 0; i < m_guildPartyCandidates.size(); ++i)
    {
        const auto &candidate = m_guildPartyCandidates[i];
        const bool selected = SelectedMember(m_guildPartyMembers,candidate.identity) != m_guildPartyMembers.end();
        button(static_cast<int>(i),84,std::to_wstring(i+1) + (selected ? L" [합류] " : L" ") +
            NpcCombatRoleName(candidate.combatRole) + L" · " + candidate.name,!bound,selected);
    }
    if (m_guildPartyCandidates.empty())
        m_renderer.Text(InteractionHud::DialogueInset*scale,panelY+90*scale,L"현재 지원 가능한 탐험가가 없습니다.",
            {.85f,.85f,.78f,1},13*scale,440*scale);
    const auto fee = GuildBondPricePerExplorer * static_cast<StoneAmount>(1+m_guildPartyMembers.size());
    if (bound) button(0,114,L"결속 완료",false,true);
    else if (!m_guildPartyMembers.empty()) button(0,114,L"F 결속 · " + std::to_wstring(fee) + L"스톤",true);
    if (!m_guildPartyMembers.empty()) button(1,114,L"0 파티 해산",true);
    button(3,114,L"Esc 닫기",true);
}

void PrototypeWorld::UpdateGuildBond(float dt)
{
    m_guildCastGlow = (std::max)(0.f,m_guildCastGlow-dt);
    if (m_guildBondUntil >= 0 && !GuildBondActive())
    {
        m_guildBondUntil = -1;
        m_systemMessages.Push(m_crystalCave ? L"[결속] 24시간이 지나 마법이 풀렸습니다. 파티는 계속 동행합니다."
            : L"[결속] 24시간이 지나 마법이 풀렸습니다. 동반 입장하려면 길드에서 다시 결속하세요.",
            SystemMessageKind::Status);
    }
}

void PrototypeWorld::ClearGuildParty()
{
    m_guildPartyMembers.clear();
    m_guildPartyCandidates.clear();
    m_guildBondUntil = -1;
    m_guildCastGlow = 0;
}

void PrototypeWorld::DrawGuildPartyHud()
{
    if (!m_showHud || m_caveMapOpen || (!m_districtWorld && !m_crystalCave) || m_guildPartyMembers.empty()) return;
    const float scale = (std::min)(m_renderer.Width()/1280.f,m_renderer.Height()/800.f);
    const float width = 360*scale, x = m_renderer.Width()-width-20*scale;
    const float y = (m_crystalCave && m_night.identity ? 198.f : 96.f)*scale;
    const auto rows = m_crystalCave ? m_guildPartyMembers.size() : 0;
    m_renderer.Rect(x,y,width,(33.f+static_cast<float>(rows)*17.f)*scale,{.025f,.07f,.06f,.93f});
    if (m_guildCastGlow>0) m_renderer.Rect(x,y,width,33*scale,{.15f,.75f,.38f,.42f*m_guildCastGlow/.8f});
    std::wstring state = GuildBondActive() ? L"결속 활성"
        : m_crystalCave ? L"원정대 · 동행 중" : L"파티 · 결속 대기";
    if (GuildBondActive() && m_inventory.FieldToolActive(TownGoods::Id::PocketWatch))
        state = L"결속 · " + TownHospitality::DateTime(m_guildBondUntil) + L"까지";
    m_renderer.Text(x+10*scale,y+6*scale,state,{.67f,1,.78f,1},14*scale,width-20*scale);
    for (size_t i = 0; i < rows; ++i)
    {
        const auto &member = m_guildPartyMembers[i];
        const auto *npc = FindCaveExplorer(member.identity);
        if (!npc && m_inactiveCaveFloor)
            for (const auto &other : m_inactiveCaveFloor->explorers)
                if (other.profile.identity == member.identity) { npc = &other; break; }
        if (!npc) continue;
        const auto status = npc->hp <= 0 ? L"사망" : npc->hostile ? L"적대" :
            npc->floor != m_caveFloor ? L"다른 층" :
                L"HP " + std::to_wstring(npc->hp) + L"/" + std::to_wstring(npc->stats.MaxHp());
        m_renderer.Text(x+10*scale,y+(29.f+static_cast<float>(i)*17.f)*scale,
            member.name+L" · "+NpcCombatRoleName(npc->profile.combatRole)+L" · "+status,
            {.89f,.92f,.88f,1},12*scale,width-20*scale);
    }
}

std::vector<PrototypeWorld::V> PrototypeWorld::GuildPartySpawns(V entry) const
{
    std::vector<V> positions;
    for (const float radius : {2.4f, 4.2f, 6.f})
        for (int direction = 0; direction < 12; ++direction)
        {
            const float angle = direction*.523598776f;
            const V spot{entry.x+std::cos(angle)*radius,entry.y,entry.z+std::sin(angle)*radius};
            if (!m_caveLayout.Walkable(spot.x,spot.z,1.25f) ||
                !m_caveLayout.ClearWalk({entry.x,entry.z},{spot.x,spot.z}) ||
                std::any_of(positions.begin(),positions.end(),[&](V other) {
                    return std::hypot(spot.x-other.x,spot.z-other.z)<1.8f;
                })) continue;
            positions.push_back(spot);
            if (positions.size() == m_guildPartyMembers.size()) return positions;
        }
    return {};
}
