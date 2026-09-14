#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
    double Distance(double x, double y, double a, double b) { return std::hypot(x-a,y-b); }
}

PrototypeWorld::PrototypeWorld(PrototypeRenderer& renderer) : m_renderer(renderer) { ResetRun(); }

std::uint64_t PrototypeWorld::Hash(int x, int y, int seed)
{
    std::uint64_t n = static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL;
    n ^= static_cast<std::uint64_t>(y) * 0xbf58476d1ce4e5b9ULL;
    n ^= static_cast<std::uint64_t>(seed) * 0x94d049bb133111ebULL + 20260914ULL;
    n ^= n >> 30; n *= 0xbf58476d1ce4e5b9ULL;
    n ^= n >> 27; n *= 0x94d049bb133111ebULL;
    return n ^ (n >> 31);
}

const wchar_t* PrototypeWorld::EssenceName(int type)
{
    return type == 0 ? L"고블린 · 마비독 / 덫" : L"비어 있음";
}

const wchar_t* PrototypeWorld::AreaName() const
{
    if (m_area == Area::Sanctuary) return L"바바리안 성지";
    return m_area == Area::City ? L"라프도니아 · 차원광장" : L"미궁 1층 · 수정 동굴";
}

bool PrototypeWorld::Ground(int x, int y) const
{
    if (m_area == Area::City) return x >= -9 && x <= 9 && y >= -7 && y <= 9;
    if (m_area == Area::Sanctuary)
        return x >= -9 && x <= 9 && y >= -8 && y <= 8 && x*x+y*y < 115;
    if (std::abs(x)>10 || std::abs(y)>10) return false;
    // Four authored chambers joined by broad, traversable corridors. One floor only.
    const auto room=[&](int cx,int cy,int rx,int ry) {
        const double dx=static_cast<double>(x-cx)/rx,dy=static_cast<double>(y-cy)/ry;
        return dx*dx+dy*dy<=1.0;
    };
    return room(-7,5,3,3) || room(-1,3,4,3) || room(6,-5,4,4) || room(-5,-4,3,3) ||
           (x>=-7 && x<=1 && y>=4 && y<=6) ||
           (x>=0 && x<=7 && y>=0 && y<=2) ||
           (x>=5 && x<=7 && y>=-5 && y<=2) ||
           (x>=-6 && x<=-4 && y>=-4 && y<=5) ||
           (x>=-5 && x<=6 && y>=-5 && y<=-3);
}

std::vector<PrototypeWorld::Drawable> PrototypeWorld::Scenery() const
{
    if (m_area == Area::Sanctuary)
        return {{-6,-4,Kind::Hut},{5,-4,Kind::Hut},{-6,4,Kind::Hut},
                {0,-5,Kind::Totem},{-2,-5,Kind::Totem},{2,-5,Kind::Totem},
                {0,0,Kind::Brazier},{-3,-2,Kind::Elder},{3,-2,Kind::Trainer},
                {4,0,Kind::Dummy},{5,1,Kind::Dummy},{-4,3,Kind::Rest},
                {6,5,Kind::Road},{-7,0,Kind::Crate},{2,5,Kind::Guard}};
    if (m_area == Area::City)
        return {{-6,-5,Kind::Tower},{6,-5,Kind::Tower},{-3,-4,Kind::Column},{3,-4,Kind::Column},
                {-4,0,Kind::Shop},{4,0,Kind::Column},{-5,4,Kind::Brazier},{5,4,Kind::Brazier},
                {0,-2,Kind::Portal},{-3,1,Kind::Clerk},{4,1,Kind::Priest},{3,4,Kind::Scout},
                {-2,-2,Kind::Guard},{2,-2,Kind::Guard},{-5,1,Kind::Crate},{6,6,Kind::Road}};
    return {{-7,6,Kind::ExitPortal},{6,-5,Kind::Core},{-5,-4,Kind::Crate},
            {-8,4,Kind::Crystal},{-7,7,Kind::Crystal},{-2,1,Kind::Crystal},
            {1,5,Kind::Crystal},{3,1,Kind::Crystal},{7,0,Kind::Crystal},
            {8,-4,Kind::Crystal},{5,-7,Kind::Crystal},{3,-5,Kind::Crystal},
            {-6,-6,Kind::Crystal},{-7,-3,Kind::Crystal}};
}

bool PrototypeWorld::Walkable(double x, double y) const
{
    for (double dx : {-.22,.22})
        for (double dy : {-.22,.22})
            if (!Ground(static_cast<int>(std::floor(x+dx)),static_cast<int>(std::floor(y+dy)))) return false;
    if (m_area == Area::City && y < -5.8) return false;
    for (const auto& p : Scenery())
    {
        double radius = 0;
        switch (p.kind)
        {
        case Kind::Hut: radius=1.25; break;
        case Kind::Tower: case Kind::Shop: radius=.85; break;
        case Kind::Core: radius=.65; break;
        case Kind::Column: case Kind::Brazier: case Kind::Totem: case Kind::Crystal:
        case Kind::Dummy: case Kind::Crate: radius=.38; break;
        default: break;
        }
        if (radius>0 && Distance(x,y,p.x,p.y)<radius+.22) return false;
    }
    return true;
}

void PrototypeWorld::Move(double& x,double& y,double dx,double dy) const
{
    if (Walkable(x+dx,y)) x+=dx;
    if (Walkable(x,y+dy)) y+=dy;
}

bool PrototypeWorld::ClearPath(double ax,double ay,double bx,double by) const
{
    const int steps=(std::max)(1,static_cast<int>(std::ceil(Distance(ax,ay,bx,by)*8)));
    for (int i=1;i<=steps;++i)
    {
        const double t=static_cast<double>(i)/steps;
        if (!Walkable(ax+(bx-ax)*t,ay+(by-ay)*t)) return false;
    }
    return true;
}

void PrototypeWorld::CreateCave()
{
    m_enemies.clear(); m_traps.clear(); m_suppliesTaken=false;
    const double positions[][2]={{-3,5},{0,3},{1,2},{-5,0},{-4,-3},
                                {1,-4},{6,-1},{7,-4},{5,-6}};
    for (const auto& p : positions) m_enemies.push_back({p[0],p[1]});
}

void PrototypeWorld::Enter(Area area)
{
    const Area previous=m_area;
    m_area=area; m_dialogOpen=false; m_moving=false; m_attack=0; m_invulnerable=1.5f;
    m_traps.clear();
    if (area==Area::Sanctuary) { m_x=5; m_y=5; }
    else if (area==Area::City)
    {
        m_x=previous==Area::Sanctuary ? 5 : 1.5;
        m_y=previous==Area::Sanctuary ? 6 : 1;
        if (previous==Area::Labyrinth) m_gateOpen=false;
    }
    else
    {
        m_x=-7; m_y=5;
        if (m_enemies.empty()) CreateCave();
    }
    m_cameraX=m_x; m_cameraY=m_y-1;
    Toast(std::wstring(AreaName())+L"\n"+Objective());
}

std::vector<PrototypeWorld::Target> PrototypeWorld::Targets() const
{
    if (m_area==Area::Sanctuary)
        return {{Interaction::Elder,-3,-2,L"장로 · 첫 원정"},
                {Interaction::Trainer,3,-2,L"전사 교관 · 훈련"},
                {Interaction::Rest,-4,3,L"휴식 · 치료 / 보급"},
                {Interaction::ToCity,6,5,L"차원광장으로 이동"}};
    if (m_area==Area::City)
        return {{Interaction::Enter,0,-2,L"1층 수정 동굴 입장"},
                {Interaction::Guild,-3,1,L"길드 · 마석 환전"},
                {Interaction::Shrine,4,1,L"신관 · 치료 / 정수 제거"},
                {Interaction::Scout,3,4,L"탐험가 · 동굴 정보"},
                {Interaction::ToSanctuary,6,6,L"바바리안 성지로 이동"}};
    return {{Interaction::Return,-7,6,L"라프도니아로 귀환"},
            {Interaction::Survey,6,-5,L"거대 수정 조사"},
            {Interaction::Supplies,-5,-4,L"버려진 보급 상자"}};
}

PrototypeWorld::Target PrototypeWorld::NearestTarget() const
{
    Target best={Interaction::None,0,0,L""}; double distance=1.75;
    for (const auto& t : Targets())
    {
        const double d=Distance(m_x,m_y,t.x,t.y);
        // Target anchors may lie inside scenery. Check the approach, not its solid center.
        if (d<distance) { best=t; distance=d; }
    }
    return best;
}

std::wstring PrototypeWorld::Objective() const
{
    if (m_reported) return L"첫 원정 완료 · 고블린 사냥과 정수 탐색을 계속할 수 있다.";
    if (!m_questAccepted) return L"성지의 장로에게 첫 원정에 대해 듣자.";
    if (!m_surveyed) return L"수정 동굴 안쪽의 거대 수정을 조사하고 살아서 돌아오자.";
    return L"조사 완료 · 성지의 장로에게 생환을 보고하자.";
}

void PrototypeWorld::Say(const std::wstring& speaker,const std::wstring& words)
{
    m_speaker=speaker; m_dialog=words; m_dialogOpen=true;
}
void PrototypeWorld::Toast(const std::wstring& words) { m_toast=words; m_toastTime=6.f; }

void PrototypeWorld::Interact()
{
    if (m_dead) return;
    if (m_dialogOpen) { m_dialogOpen=false; return; }
    const auto action=NearestTarget().action;
    // Opening an interaction must not pause away an enemy attack.
    if (m_area==Area::Labyrinth && action!=Interaction::Return && action!=Interaction::None)
        for (const auto& e : m_enemies)
            if (e.hp>0 && Distance(m_x,m_y,e.x,e.y)<3.2)
            { Toast(L"고블린이 너무 가깝다. 주변을 정리하고 조사하자."); return; }
    switch (action)
    {
    case Interaction::ToCity: Enter(Area::City); break;
    case Interaction::ToSanctuary: Enter(Area::Sanctuary); break;
    case Interaction::Enter:
        if (m_gateOpen) Enter(Area::Labyrinth);
        else Say(L"차원문 관리관",L"이번 달 입장은 끝났습니다.\nT: 다음 달 1일 자정까지 대기\n바바리안 성지에서 먼저 몸을 추스르세요.");
        break;
    case Interaction::Return: Enter(Area::City); break;
    case Interaction::Elder:
        m_questAccepted=true;
        if (m_surveyed && !m_reported)
        {
            m_reported=true; m_coins+=20;
            Say(L"성지의 장로",L"살아서 돌아왔구나. 네가 본 수정의 흔적을 기억하겠다.\n첫 원정을 마쳤다. 보급금 20닢을 받아라.\n강한 몸만 믿지 마라. 동료가 필요한 날이 온다.");
        }
        else if (m_reported)
            Say(L"성지의 장로",L"네 생환 소식이 성지에 전해졌다.\n다음 원정에서도 목숨을 먼저 챙겨라.");
        else
            Say(L"성지의 장로",L"차원광장의 문을 넘어 1층 수정 동굴로 가거라.\n안쪽 거대 수정을 조사하고 돌아와라. 고블린 무리를 조심해라.\n교관에게 배우고, 성지의 침상에서 준비를 마쳐라.");
        break;
    case Interaction::Trainer:
        if (!m_trained)
        {
            m_trained=true; ++m_body;
            Say(L"바바리안 전사 교관",L"기초 훈련을 마쳤다. 육체 +1.\nJ로 도끼를 휘두르고 왼쪽 Shift로 달려라.\n고블린의 붉은 공격 예고를 보고 물러섰다가 반격해라.");
        }
        else Say(L"바바리안 전사 교관",L"힘은 행동과 경험으로 단련된다.\n이미 마친 기초 훈련으로 능력치를 계속 올릴 수는 없다.\n수정 뒤에 숨은 고블린을 한꺼번에 끌어오지 마라.");
        break;
    case Interaction::Rest:
        m_health=100; m_medicines=(std::max)(m_medicines,2);
        Say(L"성지의 휴식처",L"상처를 치료하고 회복약을 최소 2개까지 보충했다.\nC: 회복약 사용 · 체력 35 회복\n성지에서는 안전하게 다음 원정을 준비할 수 있다.");
        break;
    case Interaction::Guild:
    {
        const int payment=m_stones*2;
        m_coins+=payment; m_stones=0;
        Say(L"탐험가 길드 · 접수원",L"마석을 환전했습니다. 화폐 +"+std::to_wstring(payment)+
            L"닢.\n새로운 종의 첫 처치에서만 경험치를 얻습니다.\n고블린을 다시 잡아도 경험치와 슬롯은 늘지 않습니다.");
        break;
    }
    case Interaction::Shrine:
        m_health=100;
        Say(L"삼신교 · 신관",L"상처를 치료했습니다.\n대화를 닫고 K: 마지막 정수 제거 · "+
            std::to_wstring(RemovalCost())+L"닢\n제거할 때마다 비용이 증가하며 정수는 사라집니다.");
        break;
    case Interaction::Scout:
        Say(L"라레르 클랜 · 탐험가",L"입구에서 동쪽 회랑을 따라가면 거대 수정이 있어.\n서쪽 샛길에는 버려진 보급 상자가 있지.\n귀환문은 입구에 하나뿐이야. 이번 탐험은 1층까지다.");
        break;
    case Interaction::Survey:
        if (!m_surveyed)
        {
            m_surveyed=true;
            Say(L"수정 동굴 · 거대 수정",L"수정 속에서 차가운 빛이 맥박친다. 조사 기록을 남겼다.\n입구의 귀환문으로 돌아가 성지의 장로에게 보고하자.");
        }
        else Toast(L"이미 조사를 마친 수정이다. 성지의 장로에게 보고하자.");
        break;
    case Interaction::Supplies:
        if (!m_suppliesTaken)
        { m_suppliesTaken=true; ++m_medicines; Toast(L"버려진 보급 상자 · 회복약 +1"); }
        else Toast(L"보급 상자는 비어 있다.");
        break;
    default: break;
    }
}

int PrototypeWorld::EssenceCount(int type) const
{
    return static_cast<int>(std::count(m_essences.begin(),m_essences.end(),type));
}
int PrototypeWorld::CombatPower() const { return m_body*4+m_mind*2+EssenceCount(0)*12+5; }

void PrototypeWorld::Defeat(Enemy& e)
{
    e.hp=0; e.windup=0; ++m_kills; m_stones+=3;
    std::wstring message=L"고블린 처치 · 마석 +3";
    if (!m_firstKill)
    {
        m_firstKill=true; ++m_experience;
        message+=L"\n새로운 종 첫 처치 · 경험치 +1 (1 / 3)";
        // One species cannot reach the next level; this remains separate from soul.
        if (m_experience>=3 && m_level<3) { m_experience-=3; ++m_level; }
    }
    if (m_kills%5==0 && m_body<16) { ++m_body; message+=L" · 육체 +1"; }
    if (m_health<=25 && !m_resolveEarned)
    { m_resolveEarned=true; ++m_mind; message+=L" · 정신 +1"; }
    if (std::uniform_int_distribution<int>(1,100)(m_random)<=8)
    { m_pending.push_back(0); message+=L"\n고블린 정수 획득! 1: 흡수"; }
    Toast(message);
}

void PrototypeWorld::Attack()
{
    if (m_dead || m_dialogOpen || m_area!=Area::Labyrinth || m_attack>0) return;
    m_attack=.42f;
    Enemy* closest=nullptr; double distance=1.7;
    for (auto& e : m_enemies)
    {
        const double d=Distance(m_x,m_y,e.x,e.y);
        if (e.hp>0 && d<distance && ClearPath(m_x,m_y,e.x,e.y)) { distance=d; closest=&e; }
    }
    if (!closest) return;
    auto& e=*closest;
    e.hp-=24+(m_body-10)*2; e.flash=.16f;
    if (EssenceCount(0)>0 && e.poisonCooldown<=0)
    { e.stun=.8f; e.windup=0; e.poisonCooldown=3.f; }
    if (e.hp<=0) Defeat(e);
}

void PrototypeWorld::Absorb(int slot)
{
    if (m_dead || m_dialogOpen || slot<0 || slot>=Slots()) return;
    if (m_pending.empty()) { Toast(L"정수는 고블린 처치 시 낮은 확률로 드롭된다."); return; }
    if (m_essences[slot]>=0) { Toast(L"이미 찬 슬롯이다. 신관에게 정수 제거를 의뢰하자."); return; }
    m_essences[slot]=m_pending.front(); m_pending.erase(m_pending.begin());
    Toast(L"고블린 정수 흡수 · 근접 마비독 / Q: 덫 생성\n인내심 +2 · 후각 +2 · 독내성 +3 · 손재주 +2 · 시각 +3");
}

void PrototypeWorld::UseTrap()
{
    if (m_dead || m_dialogOpen || m_area!=Area::Labyrinth) return;
    if (!EssenceCount(0)) { Toast(L"고블린 정수를 흡수해야 덫을 생성할 수 있다."); return; }
    if (m_trapCooldown>0) { Toast(L"덫이 아직 재사용 대기 중이다."); return; }
    m_traps.push_back({m_x,m_y,12.f}); m_trapCooldown=6.f;
    Toast(L"덫을 설치했다. 고블린을 유인하자.");
}

void PrototypeWorld::UseMedicine()
{
    if (m_dead || m_dialogOpen || m_medicineCooldown>0 || m_health>=100) return;
    if (m_medicines==0) { Toast(L"회복약이 없다. 성지로 귀환하자."); return; }
    --m_medicines; m_health=(std::min)(100,m_health+35); m_medicineCooldown=3.f;
    Toast(L"회복약 사용 · 체력 35 회복");
}

void PrototypeWorld::WaitForOpening()
{
    if (m_dead || m_dialogOpen || m_area==Area::Labyrinth || m_gateOpen) return;
    ++m_month; m_gateOpen=true; CreateCave();
    Toast(L"다음 달 1일 자정 · 수정 동굴 입장 가능\n고블린과 보급 상자가 새로 배치된다. 첫 처치 경험치는 유지된다.");
}

void PrototypeWorld::RemoveEssence()
{
    if (m_dead || m_dialogOpen || NearestTarget().action!=Interaction::Shrine) return;
    int slot=-1;
    for (int i=0;i<Slots();++i) if (m_essences[i]>=0) slot=i;
    if (slot<0 || m_coins<RemovalCost()) { Toast(L"흡수한 정수와 화폐 "+std::to_wstring(RemovalCost())+L"닢이 필요하다."); return; }
    m_coins-=RemovalCost(); ++m_removals; m_essences[slot]=-1; m_traps.clear();
    Toast(L"정수를 제거했다. 다음 비용: "+std::to_wstring(RemovalCost())+L"닢");
}

void PrototypeWorld::Die()
{
    m_health=0; m_dead=true; m_dialogOpen=false; m_moving=false; m_toastTime=0; m_attack=0;
}

void PrototypeWorld::ResetRun()
{
    m_enemies.clear(); m_traps.clear(); m_essences.fill(-1); m_pending.clear();
    m_month=m_level=m_soul=1; m_health=100; m_body=10; m_mind=5; m_medicines=2;
    m_stones=m_coins=m_experience=m_kills=m_removals=0;
    m_firstKill=m_questAccepted=m_surveyed=m_reported=m_suppliesTaken=m_trained=m_resolveEarned=false;
    m_dead=false; m_gateOpen=true; m_showHud=true; m_area=Area::Sanctuary;
    m_x=m_cameraX=0; m_y=3; m_cameraY=2;
    m_attack=m_invulnerable=m_stride=m_trapCooldown=m_medicineCooldown=0;
    m_dialogOpen=m_moving=false;
    Toast(L"바바리안 성지 · 첫 원정의 시작\n장로에게 다가가 E로 대화하자. 왼쪽 Shift: 달리기");
}

void PrototypeWorld::RestartAfterDeath() { if (m_dead) ResetRun(); }

void PrototypeWorld::Update(float dt,float horizontal,float vertical,bool running)
{
    m_time+=dt;
    if (m_dead || m_dialogOpen) return;
    for (float* timer : {&m_toastTime,&m_attack,&m_invulnerable,&m_trapCooldown,&m_medicineCooldown})
        *timer=(std::max)(0.f,*timer-dt);
    double dx=horizontal+2*vertical,dy=2*vertical-horizontal;
    const double length=std::hypot(dx,dy);
    m_moving=length>.01;
    if (m_moving)
    {
        const double speed=(running ? 4.2 : 2.7)*dt/length;
        Move(m_x,m_y,dx*speed,dy*speed); m_stride+=dt*(running ? 13 : 8);
    }
    if (m_area==Area::Labyrinth)
    {
        for (auto& trap : m_traps) trap.remaining-=dt;
        for (auto& e : m_enemies)
        {
            if (e.hp<=0) continue;
            for (float* timer : {&e.flash,&e.cooldown,&e.stun,&e.poisonCooldown})
                *timer=(std::max)(0.f,*timer-dt);
            for (auto& trap : m_traps)
                if (trap.remaining>0 && Distance(e.x,e.y,trap.x,trap.y)<.8)
                { e.stun=2.5f; e.windup=0; trap.remaining=0; }
            if (e.stun>0) continue;
            const double distance=Distance(m_x,m_y,e.x,e.y);
            if (e.windup>0)
            {
                e.windup-=dt;
                if (e.windup<=0)
                {
                    if (distance<1.35 && m_invulnerable<=0 && ClearPath(e.x,e.y,m_x,m_y))
                    {
                        m_health-=14; m_invulnerable=.5f;
                        if (m_health<=0) { Die(); break; }
                    }
                    e.cooldown=1.1f;
                }
            }
            else if (distance<1.15 && e.cooldown<=0 && ClearPath(e.x,e.y,m_x,m_y)) e.windup=.7f;
            else if (distance>1 && distance<4.5 && ClearPath(e.x,e.y,m_x,m_y))
            {
                const double speed=1.25*dt/distance;
                Move(e.x,e.y,(m_x-e.x)*speed,(m_y-e.y)*speed);
            }
        }
        m_traps.erase(std::remove_if(m_traps.begin(),m_traps.end(),
            [](const Trap& t) { return t.remaining<=0; }),m_traps.end());
    }
    const double follow=1.0-std::exp(-6.0*dt);
    m_cameraX+=(m_x-m_cameraX)*follow; m_cameraY+=(m_y-1-m_cameraY)*follow;
}

void PrototypeWorld::Zoom(int direction)
{
    m_zoom=(std::clamp)(m_zoom+direction*.08f,.65f,1.45f);
}
