#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    double Distance(double x, double y, double a, double b) { return std::hypot(x-a,y-b); }
}

PrototypeWorld::PrototypeWorld(PrototypeRenderer& renderer) : m_renderer(renderer)
{
    Toast(L"라프도니아 · 1월 1일 자정\n차원문이 열렸다. 가까이 다가가 E로 입장하자.");
}

std::uint64_t PrototypeWorld::Hash(int x, int y, int depth)
{
    std::uint64_t n = static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL;
    n ^= static_cast<std::uint64_t>(y) * 0xbf58476d1ce4e5b9ULL;
    n ^= static_cast<std::uint64_t>(depth) * 0x94d049bb133111ebULL + 20260914ULL;
    n ^= n >> 30; n *= 0xbf58476d1ce4e5b9ULL;
    n ^= n >> 27; n *= 0x94d049bb133111ebULL;
    return n ^ (n >> 31);
}

const wchar_t* PrototypeWorld::EssenceName(int species)
{
    switch (species)
    {
    case 0: return L"돌가죽 · 피해 감소";
    case 1: return L"송곳니 · 공격 강화";
    case 2: return L"바람결 · 이동 강화";
    default: return L"비어 있음";
    }
}

bool PrototypeWorld::Ground(int x, int y) const
{
    if (m_area == Area::City) return x >= -9 && x <= 9 && y >= -7 && y <= 9;
    if (std::abs(x) > 10 || std::abs(y) > 10) return false;
    if (m_area == Area::Rift) return x*x + y*y <= 100;
    // Connected corridors guarantee portal access; seeded rooms vary per floor.
    if (std::abs(x) <= 2 || std::abs(y) <= 2 || std::abs(y-5) <= 1 ||
        std::abs(y+5) <= 1 || std::abs(x-7) <= 1 || std::abs(x+7) <= 1) return true;
    return Hash((x+12)/4,(y+12)/4,m_depth) % 3 != 0;
}

bool PrototypeWorld::Walkable(double x, double y) const
{
    for (double dx : {-.2,.2})
        for (double dy : {-.2,.2})
            if (!Ground(static_cast<int>(std::floor(x+dx)),static_cast<int>(std::floor(y+dy)))) return false;
    if (m_area == Area::City)
    {
        if (y < -5.8) return false; // Rampart footprint at the rear of the plaza.
        const double obstacles[][3] = {{-4,0,1},{4,0,.65},{-3,-4,.5},{3,-4,.5},
                                       {-6,-5,1},{6,-5,1},{-5,4,.45},{5,4,.45}};
        for (const auto& o : obstacles) if (Distance(x,y,o[0],o[1]) < o[2]) return false;
    }
    return true;
}

void PrototypeWorld::Move(double& x, double& y, double dx, double dy) const
{
    if (Walkable(x+dx,y)) x += dx;
    if (Walkable(x,y+dy)) y += dy;
}

bool PrototypeWorld::ClearPath(double ax,double ay,double bx,double by) const
{
    const int steps=(std::max)(1,static_cast<int>(std::ceil(Distance(ax,ay,bx,by)*8)));
    for (int i=1;i<=steps;++i)
    {
        const double t=static_cast<double>(i)/steps;
        if (!Ground(static_cast<int>(std::floor(ax+(bx-ax)*t)),static_cast<int>(std::floor(ay+(by-ay)*t)))) return false;
    }
    return true;
}

PrototypeWorld::Floor& PrototypeWorld::CurrentFloor()
{
    const int key = m_depth*2 + (m_area == Area::Rift ? 1 : 0);
    auto found = m_floors.find(key);
    if (found != m_floors.end()) return found->second;
    Floor floor;
    const double positions[][2] = {{-2,5},{0,1},{4,0},{7,-3},{3,-5}};
    const int count = m_area == Area::Rift ? 3 : 5;
    for (int i=0; i<count; ++i)
    {
        const int species = (i+m_depth-1)%3;
        const int hp = 48 + species*10 + (std::min)(m_depth-1,15)*4;
        floor.enemies.push_back({positions[i][0],positions[i][1],species,hp});
    }
    return m_floors.emplace(key,std::move(floor)).first->second;
}

void PrototypeWorld::Enter(Area area)
{
    const bool fromRift = m_area == Area::Rift;
    m_area = area; m_dialogOpen = false; m_moving = false; m_attack = 0; m_invulnerable = 1.5f;
    if (area == Area::City)
    {
        m_x = 1.5; m_y = 3; m_gateOpen = false;
        Toast(L"라프도니아로 귀환했다. 마석과 정수는 보존된다.\nT: 다음 달 개방일까지 대기 · 신관: 치료와 정수 제거");
    }
    else
    {
        m_x = fromRift ? 5 : -7; m_y = fromRift ? 4 : 5;
        CurrentFloor();
        Toast(area == Area::Rift ? L"균열 · 푸른 심장\n불안정한 공간이다. 들어온 차원문으로 탈출할 수 있다." :
              L"미궁 · 새로운 층\nJ: 근접 공격 · 적색 원이 차오르면 물러서자.");
    }
    m_cameraX = m_x; m_cameraY = m_y-1;
}

PrototypeWorld::Target PrototypeWorld::NearestTarget() const
{
    std::vector<Target> candidates;
    if (m_area == Area::City)
        candidates = {{Interaction::Enter,0,-2,L"차원문 입장"},{Interaction::Guild,-3,1,L"길드 접수원"},
                      {Interaction::Shrine,4,1,L"신관 · 치료 / 정수 제거"},{Interaction::Scout,3,4,L"탐험가와 대화"}};
    else
    {
        candidates.push_back({Interaction::Return,-7,5,m_area == Area::Rift ? L"균열에서 나가기" : L"라프도니아 귀환"});
        if (m_area == Area::Labyrinth)
        {
            candidates.push_back({Interaction::Descend,7,-5,L"다음 층으로 이동"});
            candidates.push_back({Interaction::Rift,5,5,L"균열 · 첫 처치 지식 1개 필요"});
        }
    }
    Target best = {Interaction::None,0,0,L""}; double distance = 1.85;
    for (const auto& t : candidates)
    {
        const double d = Distance(m_x,m_y,t.x,t.y);
        if (d < distance) { best = t; distance = d; }
    }
    return best;
}

void PrototypeWorld::Say(const std::wstring& speaker, const std::wstring& words)
{
    m_speaker = speaker; m_dialog = words; m_dialogOpen = true;
}

void PrototypeWorld::Toast(const std::wstring& words) { m_toast = words; m_toastTime = 6.f; }

void PrototypeWorld::Interact()
{
    if (m_dead) return;
    if (m_dialogOpen) { m_dialogOpen = false; return; }
    switch (NearestTarget().action)
    {
    case Interaction::Enter:
        if (m_gateOpen) { m_depth = 1; Enter(Area::Labyrinth); }
        else Say(L"차원문 관리관",L"이번 달의 문은 닫혔습니다.\nT를 눌러 다음 달 1일 자정까지 기다리세요.");
        break;
    case Interaction::Guild:
        Say(L"탐험가 길드 · 접수원",L"마석 한 줌이 누군가의 내일 식사가 됩니다.\n처음 사냥한 종만 영혼력을 높여 주지요.\n정수는 함부로 흡수하지 마세요. 슬롯은 한정돼 있습니다.");
        break;
    case Interaction::Shrine:
        m_health = 100;
        Say(L"삼신교 · 신관",L"상처를 치료했습니다.\n정수를 제거하려면 대화를 닫고 K를 누르세요.\n마석 5개가 들며 마지막 정수는 영구히 사라집니다.");
        break;
    case Interaction::Scout:
        Say(L"라레르 클랜 · 탐험가",L"미궁은 이 도시 아래의 동굴이 아니야.\n저 문 너머는 전혀 다른 공간이지.\n살아서 돌아와. 한 번 죽으면 모든 것이 끝이니까.");
        break;
    case Interaction::Return: Enter(m_area == Area::Rift ? Area::Labyrinth : Area::City); break;
    case Interaction::Descend:
        if (m_depth >= 10000) Toast(L"프로토타입의 층 식별자 한도에 도달했습니다.");
        else { ++m_depth; Enter(Area::Labyrinth); }
        break;
    case Interaction::Rift:
        if (m_firstKills > 0) Enter(Area::Rift);
        else Toast(L"아직 균열에 반응할 지식이 없다. 새로운 종을 처치하자.");
        break;
    default: break;
    }
}

int PrototypeWorld::EssenceCount(int type) const
{
    return static_cast<int>(std::count(m_essences.begin(),m_essences.end(),type));
}

void PrototypeWorld::Attack()
{
    if (m_dead || m_dialogOpen || m_area == Area::City || m_attack > 0) return;
    m_attack = .42f;
    Enemy* closest = nullptr; double distance = 1.7;
    for (auto& e : CurrentFloor().enemies)
    {
        const double d = Distance(m_x,m_y,e.x,e.y);
        if (e.hp > 0 && d < distance && ClearPath(m_x,m_y,e.x,e.y)) { distance = d; closest = &e; }
    }
    if (!closest) return;
    auto& e = *closest;
    e.hp -= 26 + EssenceCount(1)*8; e.flash = .16f;
    if (e.hp > 0) return;
    e.windup = 0; m_stones += 3;
    if (!m_seen[e.species])
    {
        m_seen[e.species] = true; ++m_firstKills;
        // Guaranteed first-species drops are an explicitly labeled preview rule.
        m_pending.push_back(e.species);
        Toast(std::wstring(L"새로운 종 첫 처치 · 영혼력 +1 · 정수 획득!\n") + EssenceName(e.species) + L" / 1~3: 빈 슬롯에 흡수");
    }
    else Toast(L"마석 +3\n이미 기록된 종입니다. 첫 처치 경험치는 다시 얻지 않습니다.");
}

void PrototypeWorld::Absorb(int slot)
{
    if (m_dead || m_dialogOpen || slot < 0 || slot >= Slots()) return;
    if (m_pending.empty()) { Toast(L"아직 획득한 정수가 없습니다."); return; }
    if (m_essences[slot] >= 0) { Toast(L"이미 찬 슬롯입니다. 도시의 신관에게 정수 제거를 의뢰하세요."); return; }
    m_essences[slot] = m_pending.front(); m_pending.erase(m_pending.begin());
    Toast(std::wstring(L"정수를 흡수했습니다.\n") + EssenceName(m_essences[slot]));
}

void PrototypeWorld::WaitForOpening()
{
    if (m_dead || m_dialogOpen || m_area != Area::City || m_gateOpen) return;
    ++m_month; m_gateOpen = true;
    Toast(L"다음 달 1일 자정 · 차원문 개방\n이번 프로토타입에서는 T로 도시 대기 시간을 생략합니다.");
}

void PrototypeWorld::RemoveEssence()
{
    if (m_dead || m_dialogOpen || NearestTarget().action != Interaction::Shrine) return;
    int slot = -1;
    for (int i=0; i<Slots(); ++i) if (m_essences[i]>=0) slot=i;
    if (slot<0 || m_stones<5) { Toast(L"제거할 정수와 마석 5개가 필요합니다."); return; }
    m_stones -= 5; m_essences[slot] = -1;
    Toast(L"마석 5개를 지불하고 마지막 정수를 제거했습니다.");
}

void PrototypeWorld::Die()
{
    m_health = 0; m_dead = true; m_dialogOpen = false; m_moving = false;
    m_toastTime = 0; m_attack = 0;
}

void PrototypeWorld::RestartAfterDeath()
{
    if (!m_dead) return;
    m_floors.clear(); m_essences.fill(-1); m_seen.fill(false); m_pending.clear();
    m_depth = m_month = 1; m_health = 100; m_stones = m_firstKills = 0;
    m_dead = false; m_gateOpen = true; m_showHud = true; m_area = Area::City;
    m_x = m_cameraX = 1.5; m_y = 3; m_cameraY = 1;
    m_attack = m_invulnerable = m_stride = 0; m_dialogOpen = false;
    Toast(L"새로운 탐험가 · 처음부터 시작\n이전 시도의 정수, 마석, 처치 기록과 미궁 상태는 초기화되었습니다.");
}

void PrototypeWorld::Update(float dt, float horizontal, float vertical, bool running)
{
    m_time += dt;
    if (m_dead || m_dialogOpen) return;
    m_toastTime = (std::max)(0.f,m_toastTime-dt);
    m_attack = (std::max)(0.f,m_attack-dt);
    m_invulnerable = (std::max)(0.f,m_invulnerable-dt);
    double dx = horizontal+2*vertical, dy = 2*vertical-horizontal;
    const double length = std::hypot(dx,dy);
    m_moving = length > .01;
    if (m_moving)
    {
        const double speed = ((running ? 4.2 : 2.7)+EssenceCount(2)*.5)*dt/length;
        Move(m_x,m_y,dx*speed,dy*speed); m_stride += dt*(running ? 13 : 8);
    }
    if (m_area != Area::City)
        for (auto& e : CurrentFloor().enemies)
        {
            if (e.hp <= 0) continue;
            e.flash = (std::max)(0.f,e.flash-dt); e.cooldown = (std::max)(0.f,e.cooldown-dt);
            const double distance = Distance(m_x,m_y,e.x,e.y);
            if (e.windup > 0)
            {
                e.windup -= dt;
                if (e.windup <= 0)
                {
                    if (distance < 1.35 && m_invulnerable <= 0 && ClearPath(e.x,e.y,m_x,m_y))
                    {
                        m_health -= (std::max)(2,16+e.species*3-EssenceCount(0)*4);
                        m_invulnerable = .5f;
                        if (m_health <= 0) { Die(); break; }
                    }
                    e.cooldown = 1.1f;
                }
            }
            else if (distance < 1.15 && e.cooldown <= 0) e.windup = .7f;
            else if (distance > 1 && distance < 4.5)
            {
                const double speed = (1.2+e.species*.15)*dt/distance;
                Move(e.x,e.y,(m_x-e.x)*speed,(m_y-e.y)*speed);
            }
        }
    const double follow = 1.0-std::exp(-6.0*dt);
    m_cameraX += (m_x-m_cameraX)*follow; m_cameraY += (m_y-1-m_cameraY)*follow;
}

void PrototypeWorld::Zoom(int direction)
{
    m_zoom = (std::clamp)(m_zoom+direction*.08f,.65f,1.45f);
}
