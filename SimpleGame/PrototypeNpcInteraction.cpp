#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include "TownHospitality.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <initializer_list>
#include <sstream>

namespace
{
constexpr float TalkDistance = 3.5f;

struct SpeechVariants
{
    const wchar_t *common;
    const wchar_t *polite;
    const wchar_t *barbarian;
    const wchar_t *softBarbarian;
};

const wchar_t *Speech(const NpcState &npc, SpeechVariants lines)
{
    if (npc.race == NpcRace::Barbarian)
        return npc.female ? lines.softBarbarian : lines.barbarian;
    return NpcUsesPoliteSpeech(npc) ? lines.polite : lines.common;
}

const wchar_t *OpeningSpeech(const NpcState &npc, std::initializer_list<SpeechVariants> lines)
{
    const size_t index = (npc.identity + npc.greetings) % lines.size();
    return Speech(npc, lines.begin()[index]);
}

std::wstring Profile(const NpcState &npc)
{
    std::wstring text = npc.name + L" · " + NpcAncestryName(npc.appearance) + L" · " +
                        (npc.citizen ? L"시민" : L"비시민") + L" / " + NpcSocialClassName(npc.socialClass) +
                        L" · " + NpcOccupationDetails(npc.occupation).name;
    if (npc.combatRole != NpcCombatRole::None)
        text += std::wstring(L" · ") + NpcCombatRoleName(npc.combatRole);
    if (npc.fieldDuty != NpcFieldDuty::None)
        text += std::wstring(L" · ") + NpcFieldDutyName(npc.fieldDuty);
    if (npc.training == NpcTraining::Arcane)
        text += L" · 마법 수련";
    else if (npc.training == NpcTraining::Divine)
        text += L" · 신성 수련";
    return text;
}

const wchar_t *StreetDisposition(const NpcState &npc)
{
    switch (npc.personality)
    {
    case NpcPersonality::Sociable:
    case NpcPersonality::Bold:
        return OpeningSpeech(npc, {
            {L"반갑네. 무슨 일이 있나?", L"반가워요. 무슨 일로 오셨어요?", L"하하, 나한테 볼일 있어?", L"반갑다! 나한테 할 말 있어?"},
            {L"반갑네. 어디 가는 길인가?", L"안녕하세요. 어디 가는 길이에요?", L"어디 가는 길이냐? 급한 일 없으면 얘기나 하자!", L"어디 가? 바쁘지 않으면 얘기나 하자."}});
    case NpcPersonality::Reserved:
    case NpcPersonality::Cautious:
    case NpcPersonality::Suspicious:
        return OpeningSpeech(npc, {
            {L"나한테 볼일 있나?", L"저한테 볼일 있으세요?", L"나 불렀냐?", L"나한테 볼일 있어?"},
            {L"흠. 무슨 일인지 먼저 말해 보게.", L"무슨 일인지 먼저 말씀해 주실래요?", L"무슨 일인데? 말해 봐.", L"무슨 일인지 먼저 말해 봐."}});
    case NpcPersonality::Practical:
    case NpcPersonality::Meticulous:
    case NpcPersonality::Frugal:
        return OpeningSpeech(npc, {
            {L"길을 찾는 중인가? 어디로 가는지 말해 보게.", L"길 찾으세요? 이 근처라면 알아요.", L"길 찾냐? 근처라면 내가 안다.", L"길 찾고 있어? 이 근처면 알려 줄게."},
            {L"잠깐이면 괜찮네. 무엇이 궁금한가?", L"잠깐이면 괜찮아요. 뭐가 궁금하세요?", L"지금은 시간 있다. 뭘 알고 싶어?", L"지금은 괜찮아. 뭘 물어보려고?"}});
    case NpcPersonality::Loyal:
        return OpeningSpeech(npc, {
            {L"무슨 일인가? 내가 도울 수 있는 일이면 말하게.", L"무슨 일이세요? 제가 도울 수 있으면 좋겠어요.", L"무슨 일인데? 내가 도울 수 있으면 돕지!", L"무슨 일이야? 도울 일 있으면 말해."},
            {L"무슨 일인가? 내게 할 말이 있으면 편히 하게.", L"도움이 필요한 일이에요? 들어 볼게요.", L"손이 필요하냐? 얘기해 봐.", L"손이 모자라면 말해. 뭐부터 하면 돼?"}});
    case NpcPersonality::Proud:
    case NpcPersonality::Ambitious:
        return OpeningSpeech(npc, {
            {L"나를 찾았나? 그래, 용건을 말해 보게.", L"저를 찾으셨어요? 무슨 일인지 들어 볼게요.", L"날 찾았다고? 그래, 용건이 뭐냐?", L"나를 찾았어? 좋아, 무슨 일인데?"},
            {L"내가 아는 일이라면 바로 답해 주겠네. 무슨 일인가?", L"제가 아는 일이라면 바로 말씀드릴게요. 무슨 일이에요?", L"뭐든 물어봐. 아는 건 바로 말해 준다!", L"물어봐. 내가 아는 건 바로 말해 줄게."}});
    default:
        return OpeningSpeech(npc, {
            {L"무슨 일인가? 이 근처에서 찾는 곳이라도 있나?", L"무슨 일이에요? 이 근처에 찾는 곳이 있어요?", L"뭐 찾는 거냐? 어디 가는데?", L"뭐 찾고 있어? 어디 가는 길이야?"},
            {L"그래, 듣고 있네. 무슨 얘긴가?", L"네, 듣고 있어요. 무슨 얘기예요?", L"듣고 있다. 하고 싶은 말 해 봐.", L"듣고 있어. 무슨 얘기야?"}});
    }
}

const wchar_t *Greeting(const NpcState &npc)
{
    switch (npc.occupation)
    {
    case NpcOccupation::Merchant:
        return OpeningSpeech(npc, {
            {L"찾는 물건이 있나? 천천히 둘러보게.", L"어서 오세요. 찾는 물건 있으세요?", L"뭐 찾냐? 둘러봐!", L"어서 와. 찾는 거 있어?"},
            {L"둘러보다 궁금한 게 있으면 부르게.", L"천천히 보세요. 궁금한 게 있으면 물어보세요.", L"마음에 드는 게 있으면 집어 봐!", L"천천히 봐. 궁금하면 물어보고."}});
    case NpcOccupation::Blacksmith:
        return OpeningSpeech(npc, {
            {L"어디가 상했나? 장비를 이리 보여 주게.", L"손볼 장비가 있으면 보여 주세요. 상태부터 볼게요.", L"장비 좀 봐 달라고? 이리 줘!", L"어디가 상했어? 이리 보여 줘."},
            {L"수리가 필요하오? 그럼 장비부터 봅시다.", L"수리 맡기러 오셨어요? 어디가 불편한지 먼저 볼게요.", L"수리하러 왔냐? 어디 보자!", L"수리하러 왔어? 어디 보자."}});
    case NpcOccupation::Alchemist:
        return OpeningSpeech(npc, {
            {L"약재 때문에 왔나? 무슨 일인지 말해 보게.", L"약재 때문에 오셨어요? 무슨 일이세요?", L"약재 때문에 왔냐? 말해 봐.", L"약재 때문에 왔어? 무슨 일인데?"},
            {L"공방에 볼일이 있나?", L"공방에 볼일이 있으세요? 어떤 일로 오셨어요?", L"공방엔 무슨 일로 왔어?", L"공방에 볼일 있어? 무슨 일이야?"}});
    case NpcOccupation::Innkeeper:
        return OpeningSpeech(npc, {
            {L"여관을 찾았나? 여기 맞네.", L"여관 찾으셨어요? 여기 맞아요.", L"여관 찾냐? 여기다!", L"여관 찾았어? 여기 맞아."},
            {L"여관에 무슨 볼일인가? 들어 보겠네.", L"여관에 무슨 일이세요? 말씀해 보세요.", L"여관엔 무슨 일로 왔어?", L"무슨 일로 왔어? 얘기해 봐."}});
    default:
        break;
    }

    if (npc.socialPartner)
        return Speech(npc, {L"아, 나를 부른 건가?", L"아, 저 부르셨어요?",
                            L"어, 나 불렀냐?", L"어, 나 불렀어?"});
    if (npc.activity == NpcActivity::Work)
        return OpeningSpeech(npc, {
            {L"내게 볼일이 있나? 무엇 때문인가?", L"저를 찾으셨어요? 무슨 일이에요?", L"나한테 볼일 있어? 말해 봐!", L"나한테 볼일 있어? 지금 말해도 돼."},
            {L"어서 오게. 어떤 일로 왔나?", L"어서 오세요. 어떤 일로 오셨어요?", L"어서 와! 무슨 일로 왔냐?", L"어서 와. 무슨 일로 왔어?"}});
    if (npc.activity == NpcActivity::Rest && npc.greetings % 3 != 2)
        return OpeningSpeech(npc, {
            {L"아, 내게 할 말이 있나?", L"아, 저한테 하실 말씀 있으세요?", L"어, 나 불렀냐? 무슨 일이야?", L"어, 나한테 할 말 있어?"},
            {L"그래, 무슨 일인가?", L"네, 무슨 일이세요?", L"그래, 무슨 일인데?", L"응, 무슨 일이야?"}});
    if (npc.activity == NpcActivity::Browsing && npc.greetings % 2 == 0)
        return Speech(npc, {L"그쪽도 뭐 찾는 물건이 있나?", L"혹시 찾는 물건 있으세요?", L"너도 뭐 보러 왔어?", L"뭐 찾으러 왔어?"});
    return StreetDisposition(npc);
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
    case NpcPersonality::Sociable:
    case NpcPersonality::Bold:
        return OpeningSpeech(npc, {
            {L"발소리가 나서 긴장했는데 사람이었군. 반갑네.", L"발소리에 놀랐는데 사람이었네요. 반가워요.", L"하하, 괴물인 줄 알았는데 사람이네!", L"발소리에 놀랐잖아. 사람이라 다행이다!"},
            {L"자네도 혼자 왔나? 이리 와서 얘기하게.", L"혹시 혼자 오셨어요? 이쪽에서 얘기해요.", L"혼자냐? 나도 혼자다! 할 말 있으면 이리 와.", L"혼자 왔어? 나도 그래. 이리 와서 얘기하자."}});
    case NpcPersonality::Loyal:
        return OpeningSpeech(npc, {
            {L"혼자 경계하기가 쉽지 않군. 자넨 일행이 있나?", L"혼자서 사방을 살피려니 힘드네요. 일행이 있으세요?", L"혼자서 사방을 보는 건 힘들더라. 넌 일행 있어?", L"혼자선 사방을 살피기가 힘드네. 넌 일행 있어?"},
            {L"잠들 때 등을 맡길 사람이 있으면 좀 낫겠군. 자네는 어때?", L"여기선 마음 놓고 눈 붙이기도 어렵네요. 같이 온 분이 있어요?", L"여기서 혼자 잠들 순 없지. 넌 어떻게 할 거야?", L"혼자선 잠들기가 영 불안하네. 넌 어떻게 할 거야?"}});
    case NpcPersonality::Proud:
    case NpcPersonality::Ambitious:
        return OpeningSpeech(npc, {
            {L"안쪽으로 갈 생각인가? 어디까지 가 보려 하나?", L"안쪽으로 가세요? 어디까지 갈 생각이에요?", L"안으로 가냐? 어디까지 갈 건데?", L"안으로 가려고? 어디까지 갈 거야?"},
            {L"더 안쪽에도 사람이 있던가?", L"더 안쪽에도 사람이 있었어요?", L"더 안쪽에도 사람이 있었냐?", L"더 안쪽에도 사람 있었어?"}});
    case NpcPersonality::Practical:
    case NpcPersonality::Frugal:
    case NpcPersonality::Meticulous:
        return OpeningSpeech(npc, {
            {L"어느 쪽에서 왔나? 그쪽 길은 지날 만했나?", L"어느 쪽에서 오셨어요? 그쪽 길은 지날 만했어요?", L"어느 쪽에서 왔냐? 그쪽 길은 괜찮았어?", L"어느 쪽에서 왔어? 그쪽 길은 괜찮았어?"},
            {L"오는 길에 몬스터를 봤나? 어디쯤이었나?", L"오는 길에 몬스터 보셨어요? 어디쯤이었어요?", L"오는 길에 괴물 봤냐? 어디 있었어?", L"오는 길에 뭐 만났어? 어디쯤이었는데?"}});
    case NpcPersonality::Reserved:
    case NpcPersonality::Cautious:
    case NpcPersonality::Suspicious:
        return OpeningSpeech(npc, {
            {L"거기서 말해 주게. 무슨 일인가?", L"거기서 말씀해 주세요. 무슨 일이에요?", L"거기서 말해. 무슨 일이냐?", L"거기서 얘기해. 무슨 일이야?"},
            {L"오는 길에 따라붙은 놈은 없었나?", L"오는 길에 뒤를 쫓아온 건 없었어요?", L"뒤에 붙은 놈은 없었냐?", L"오는 길에 뭐가 따라오진 않았어?"}});
    default:
        return OpeningSpeech(npc, {
            {L"그래, 무슨 일인가? 오는 길에 별일은 없었나?", L"네, 무슨 일이세요? 오는 길은 괜찮았어요?", L"나 불렀냐? 오는 길에 뭐라도 만났어?", L"나 불렀어? 오는 길에 뭐라도 만났어?"},
            {L"여기서 다른 탐험가를 만났나?", L"이 근처에서 다른 탐험가 보셨어요?", L"이 근처에 다른 탐험가도 있었냐?", L"이 근처에서 다른 탐험가 봤어?"}});
    }
}

const wchar_t *CaveAcquaintance(const NpcState &npc, const NightCompanion::Relation &relation, bool inCave)
{
    if (!inCave && relation.hostileEncounter)
    {
        if (npc.personality == NpcPersonality::Bold || npc.personality == NpcPersonality::Proud)
            return OpeningSpeech(npc, {
                {L"여기서도 시비를 걸 셈인가? 어디 해 보게.", L"여기서도 시비 걸고 싶어요? 어디 해 봐요.", L"여기서도 한판 붙고 싶냐? 덤벼!", L"여기서도 덤빌 거야? 어디 해 봐."},
                {L"한 발만 더 와 보게. 나도 가만있진 않을 테니.", L"한 발만 더 와 봐요. 저도 가만있지 않을 테니까.", L"한 발만 더 와 봐! 그땐 나도 가만 안 있는다.", L"거기 서. 한 발만 더 오면 나도 가만 안 있어."}});
        return OpeningSpeech(npc, {
            {L"미궁에서 있었던 일은 안 잊었네. 내 앞에서 비키게.", L"미궁에서 있었던 일, 안 잊었어요. 내 앞에서 비켜요.", L"미궁에서 있었던 일은 안 잊었어. 내 앞에서 꺼져.", L"미궁에서 있었던 일, 안 잊었어. 내 앞에서 비켜."},
            {L"거기서 멈추게. 자네와 할 얘긴 없네.", L"더 가까이 오지 마요. 당신하고 할 얘기 없어요.", L"다가오지 마. 너랑 할 얘긴 없어.", L"거기 서. 너랑은 할 말 없어."}});
    }
    if (relation.affection < -20)
        return Speech(npc, {L"자네였군. 무슨 일인가?", L"당신이군요. 무슨 일이죠?",
                            L"또 너냐. 무슨 일이야?", L"너였어? 무슨 일이야?"});
    if (inCave)
        return OpeningSpeech(npc, {
            {L"자네였나. 또 마주쳤군.", L"아, 또 마주쳤네요.", L"어, 너잖아! 또 만났네.", L"어, 너였구나. 또 만났네."},
            {L"낯익은 얼굴이군. 무슨 일인가?", L"아, 반가워요. 무슨 일이에요?", L"오, 너구나! 무슨 일이야?", L"너였구나! 무슨 일이야?"}});
    return OpeningSpeech(npc, {
        {L"미궁에서 만났던 자네군. 무사히 돌아왔구먼.", L"미궁에서 뵀죠? 무사히 돌아오셨네요.",
         L"미궁에서 본 너구나! 잘 돌아왔네!", L"미궁에서 봤던 너구나. 무사했네!"},
        {L"아, 자네였군. 미궁 밖에서 보니 반갑네.", L"아, 미궁에서 만났던 분이죠? 여기서 보니 반가워요.",
         L"어, 너잖아! 밖에서 보니 좋네!", L"어, 너구나! 밖에서 보니 반갑다."}});
}

const wchar_t *AssaultSpeech(const NpcState &npc, const NightCompanion::Relation *relation = nullptr)
{
    const bool bold = npc.personality == NpcPersonality::Bold || npc.personality == NpcPersonality::Proud;
    if (relation && relation->aidedAssault)
        return OpeningSpeech(npc, {
            {L"그때 자넬 말렸어야 했네. 나까지 칼을 뽑은 게 후회되는군.", L"그때 말렸어야 했어요. 저까지 칼을 뽑은 게 후회돼요.", L"그때 널 말렸어야 했어. 나까지 덤비는 게 아니었는데.", L"그때 널 말렸어야 했어. 나도 칼 뽑은 게 후회돼."},
            {L"그 사람한테 먼저 칼을 뽑더군. 다음엔 내 차례인가?", L"그 사람한테 먼저 칼을 뽑았잖아요. 다음엔 저예요?", L"네가 먼저 칼을 뽑았지. 다음은 나냐?", L"네가 먼저 칼을 뽑았잖아. 다음엔 나한테도 그럴 거야?"}});
    if (relation && relation->witnessedAssault)
        return Speech(npc,{L"자네가 먼저 칼을 뽑는 걸 내 눈으로 봤네. 거기서 말하게.",L"당신이 먼저 칼을 뽑는 걸 제가 봤어요. 거기서 말해요.",L"네가 먼저 덤비는 거 똑똑히 봤다. 더 오지 마.",L"네가 먼저 덤비는 걸 봤어. 더 다가오지 마."});
    if (bold)
        return OpeningSpeech(npc, {
            {L"미궁에서 사람을 친 게 자넨가? 내 앞에서 썩 비키게.",L"미궁에서 사람을 친 게 당신이에요? 당장 비켜요.",L"미궁에서 사람 친 게 너냐? 내 앞에서 꺼져!",L"미궁에서 사람 친 게 너야? 당장 비켜!"},
            {L"거기 서게. 한 발 더 오면 나도 칼을 뽑겠네.",L"거기 서요. 더 다가오면 저도 칼을 뽑을 거예요.",L"거기 서! 한 발 더 오면 나도 칼 뽑는다!",L"거기 서. 더 오면 나도 칼 뽑을 거야!"}});
    return OpeningSpeech(npc, {
        {L"미궁에서 있었던 일은 들었네. 손은 무기에서 떼고 말하게.",L"미궁에서 있었던 일은 들었어요. 손을 무기에서 떼고 말해요.",L"미궁 얘기는 들었어. 무기에서 손 떼고 말해.",L"미궁에서 무슨 일이 있었는지 들었어. 무기에서 손 떼고 말해."},
        {L"거기서 말해 주게. 자네 가까이 있고 싶진 않네.",L"거기서 말해요. 더 가까이 오지는 말고요.",L"할 말 있으면 거기서 해. 다가오지 마.",L"할 말은 거기서 해. 더 가까이 오지 마."}});
}
}

const wchar_t *PrototypeWorld::NightSpeech(const NpcState &npc, NightLine line)
{
    switch (line)
    {
    case NightLine::Reassurance:
        return Speech(npc, {L"이번에는 내가 다 잘 때까지 경계를 서 주게.", L"이번에는 제가 다 잘 때까지 경계를 서 주세요.",
                            L"이번엔 내 몫의 잠을 끝까지 지켜라. 약속해!", L"이번엔 내가 다 잘 때까지 꼭 지켜 줘."});
    case NightLine::Resting:
        return Speech(npc, {L"아직 교대할 때가 아닐세. 조금만 더 기다리게.", L"아직 교대할 때가 아니에요. 조금만 더 기다려 주세요.",
                            L"아직 교대할 때가 아니다. 조금 더 버텨!", L"아직 교대할 때가 아니야. 조금만 더 버티자."});
    case NightLine::RestOffer:
        return Speech(npc, {L"여기서 잠깐 눈을 붙일 텐가?", L"여기서 잠깐 눈 좀 붙일까요?",
                            L"좋아! 여기서 한숨 자고 가자.", L"여기서 한숨 자고 갈까?"});
    case NightLine::RefusalCooldown:
        return Speech(npc, {L"아직 마음이 바뀌진 않았네.", L"미안해요. 아직은 같이 쉬기 어려워요.",
                            L"아직 네게 등을 맡길 생각은 없다.", L"아직은 네게 등을 맡길 마음이 없어."});
    case NightLine::ProposalTerms:
        return Speech(npc, {L"두 시간씩 번갈아 경계하지. 서로 두 번씩 자면 헤어지는 걸세.",
                            L"두 시간씩 번갈아 망을 봐요. 둘 다 두 번씩 자고 나면 각자 가는 거예요.",
                            L"두 시간씩 돌아가며 망을 봐! 둘 다 두 번씩 자면 각자 간다.",
                            L"두 시간씩 번갈아 망을 보자. 둘 다 두 번씩 자고 나면 각자 가면 돼."});
    case NightLine::Refused:
        if (npc.personality == NpcPersonality::Cautious || npc.personality == NpcPersonality::Suspicious)
            return Speech(npc, {L"지금 자네한테 경계를 맡길 순 없네. 이번엔 사양하지.",
                                L"아직 서로 잘 모르잖아요. 지금은 어려워요.",
                                L"너를 뭘 믿고 잠들어? 이번엔 됐다.", L"아직 너를 잘 모르잖아. 이번엔 됐어."});
        return Speech(npc, {L"미안하네. 지금은 혼자 움직이는 게 낫겠네.", L"미안해요. 지금은 혼자 움직이는 게 낫겠어요.",
                            L"싫다. 지금은 네게 등을 맡길 수 없어.", L"이번엔 어려워. 아직 네게 등을 맡길 수 없어."});
    case NightLine::Accepted:
        return Speech(npc, {L"좋네. 쉴 자리를 찾으면 말해 주게. 그때 누가 먼저 잘지 정하지.",
                            L"좋아요. 쉴 자리를 찾으면 알려 주세요. 그때 누가 먼저 잘지 정해요.",
                            L"좋다! 내 차례엔 내가 확실히 지켜 주마. 먼저 쉴 곳을 찾아라.",
                            L"좋아. 내 차례엔 확실히 지켜 줄게. 쉴 자리를 찾으면 불러."});
    case NightLine::ConfirmEnd:
        return Speech(npc, {L"여기서 헤어지자는 건가?", L"그럼 여기서 각자 가는 거예요?",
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
            if (explorer->assaultConversation)
                m_dialogueText=AssaultSpeech(explorer->profile,&explorer->relation);
            else if (explorer->profile.identity==m_night.identity)
                m_dialogueText=NightSpeech(explorer->profile, m_night.awaitingAgreement ? NightLine::Reassurance :
                    m_night.rest ? NightLine::Resting : NightLine::RestOffer);
            else if (explorer->guildPartySlot && !m_night.rest)
                m_dialogueText=NightSpeech(explorer->profile, NightLine::RestOffer);
            else if (explorer->relation.witnessedAssault || explorer->relation.aidedAssault)
                m_dialogueText=AssaultSpeech(explorer->profile,&explorer->relation);
            else if (!HasCaveGuildParty() && m_gameMinutes<explorer->relation.rejectedUntil)
                m_dialogueText=NightSpeech(explorer->profile, NightLine::RefusalCooldown);
            else
            {
                m_dialogueText = explorer->relation.metPlayer
                    ? CaveAcquaintance(explorer->profile, explorer->relation, true)
                    : CaveGreeting(explorer->profile);
                ++explorer->profile.greetings;
            }
            explorer->relation.metPlayer = true;
            NightDialogueHelp(*explorer);
            explorer->profile.yaw=std::atan2(explorer->position.x-m_player.x,m_player.z-explorer->position.z);
            CancelPlayerAttack();
            m_moving=false;
        }
        else if (explorer->assaultConversation)
        {
            explorer->assaultConversation = false;
            if (explorer->guildPartySlot && !m_night.rest)
            {
                m_dialogueText = NightSpeech(explorer->profile,NightLine::RestOffer);
                NightDialogueHelp(*explorer);
            }
            else CloseNpcDialogue();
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
        if (found->occupation == NpcOccupation::GuildClerk && m_worldHistory.ReportToGuild(m_monitorClock,found->identity))
            m_systemMessages.Push(L"[명성] 전과 보고 완료 · 바바리안의 업적 소식이 도시로 전해집니다.");
        const auto memory = m_caveExplorerMemory.find(found->identity);
        const bool hostile = memory != m_caveExplorerMemory.end() && memory->second.relation.hostileEncounter;
        m_dialogueText = memory != m_caveExplorerMemory.end() && (memory->second.relation.metPlayer || hostile)
            ? CaveAcquaintance(*found, memory->second.relation, false) : Greeting(*found);
        const bool firsthand = memory != m_caveExplorerMemory.end() &&
            (memory->second.relation.aidedAssault || memory->second.relation.witnessedAssault);
        if (firsthand) m_dialogueText = AssaultSpeech(*found,&memory->second.relation);
        if (!firsthand && !hostile && found->occupation == NpcOccupation::Explorer)
        {
            const int standing = m_npcSocial.PlayerStanding(*found,m_monitorClock);
            if (standing < 0 || m_worldHistory.Infamy() >= WorldHistory::KnownInfamy)
                m_dialogueText = AssaultSpeech(*found);
            else if (standing > 0 || m_worldHistory.Fame() >= WorldHistory::KnownFame)
                m_dialogueText = NpcUsesPoliteSpeech(*found) ? L"길드에 올라온 전과 얘기 들었어요. 미궁에서 꽤 활약하셨다면서요?"
                    : found->race == NpcRace::Barbarian ? L"네가 그 바바리안이구나! 미궁에서 한바탕했다며?"
                    : L"길드에서 자네 전과를 들었네. 미궁에서 제법 활약했더군.";
        }
        else if (!firsthand && !hostile && m_npcSocial.PlayerStanding(*found,m_monitorClock) < 0)
            m_dialogueText = AssaultSpeech(*found);
        ++found->greetings;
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
        if (hostile) m_dialogueRole += L" · 관계: 적대";
        if (m_districtWorld && found->occupation == NpcOccupation::GuildClerk)
            OpenGuildParty(*found);
        if (m_districtWorld && found->occupation == NpcOccupation::Investigator)
        {
            m_guildInvestigationDialogue = true;
            const auto &cases = m_worldHistory.GuildCases();
            m_guildCase = cases.empty() ? 0 : cases.size()-1;
            ShowGuildCase();
        }
        if (found->shop != ShopKind::None)
            m_dialogueRole += std::wstring(L" · ") + ShopName(found->shop);
        m_townService = found->occupation == NpcOccupation::Merchant ? TownService::Shop
                        : found->occupation == NpcOccupation::Blacksmith ? TownService::Repair
                        : found->occupation == NpcOccupation::Innkeeper ? TownService::Lodging
                        : found->occupation == NpcOccupation::Cook ? TownService::Meals
                        : found->occupation == NpcOccupation::Priest ? TownService::EssenceRemoval : TownService::None;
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
    m_guildPartyDialogue = false;
    m_guildRankDialogue = false;
    m_guildInvestigationDialogue = false;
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
    m_townMealTime = 0;
    m_serviceResult.clear();
}

void PrototypeWorld::ShowGuildCase()
{
    const auto &cases = m_worldHistory.GuildCases();
    if (cases.empty())
    {
        m_dialogueText = L"접수된 미궁 습격 사건이 없습니다.";
        return;
    }
    const auto &entry = cases[m_guildCase];
    const auto eyewitnesses = entry.witnesses.size() - (entry.victimSurvived ? 1u : 0u);
    const wchar_t *finding = entry.finding == WorldHistory::GuildFinding::Corroborated ? L"유죄 · 사형 집행령" :
        entry.finding == WorldHistory::GuildFinding::Legacy ? L"이전 기록 · 증언 출처 확인 불가" :
        entry.finding == WorldHistory::GuildFinding::Insufficient ? L"진술 부족 · 판단 보류" :
        entry.CanRequestReview() ? L"접수 · 조사 대기" : L"조사 중";
    m_dialogueText = L"사건 기록 " + std::to_wstring(m_guildCase+1) + L" / " + std::to_wstring(cases.size()) +
        L" · 피해자 " + entry.victim + L" · " + finding +
        L"\n피해자 진술 " + (entry.victimSurvived ? L"있음" : L"없음") +
        L" · 귀환한 직접 목격자 " + std::to_wstring(eyewitnesses) + L"명";
    const size_t firstWitness = entry.victimSurvived ? 1 : 0;
    std::wstring names;
    for (size_t i = firstWitness; i < entry.witnesses.size() && i < firstWitness+2; ++i)
    {
        const auto witness = m_caveExplorerMemory.find(entry.witnesses[i]);
        if (witness == m_caveExplorerMemory.end()) continue;
        if (!names.empty()) names += L", ";
        names += witness->second.profile.name;
    }
    if (entry.verdictAt >= 0)
        m_dialogueText += L"\n판정 예정 · " + TownHospitality::DateTime(entry.verdictAt);
    else if (entry.CanRequestReview())
        m_dialogueText += L"\n유죄 기준 · 피해자와 독립 목격자 1명, 또는 독립 목격자 2명. 가담자 제외.";
    else if (!names.empty()) m_dialogueText += L"\n독립 목격자 · " + names;
}

bool PrototypeWorld::GuildInvestigationKey(unsigned char key)
{
    if (!m_guildInvestigationDialogue) return false;
    if (key == 27)
    {
        CloseNpcDialogue();
        return true;
    }
    if (key != 'f' && key != '1' && key != '2') return false;
    UpdateNpcInteraction();
    if (!m_guildInvestigationDialogue) return true;
    const auto &cases = m_worldHistory.GuildCases();
    if (key == '1' && m_guildCase > 0) --m_guildCase;
    if (key == '2' && m_guildCase+1 < cases.size()) ++m_guildCase;
    if (key == 'f' && m_worldHistory.StartGuildReview(m_guildCase, m_gameMinutes))
        m_systemMessages.Push(L"[길드 조사] 조사를 시작했습니다. 판정 예정 · " +
            TownHospitality::DateTime(cases[m_guildCase].verdictAt), SystemMessageKind::Status);
    ShowGuildCase();
    return true;
}

void PrototypeWorld::UpdateGuildInvestigations()
{
    const auto &cases = m_worldHistory.GuildCases();
    for (size_t i = 0; i < cases.size(); ++i)
    {
        if (!m_worldHistory.ResolveGuildReview(i, m_gameMinutes)) continue;
        const auto &entry = cases[i];
        const std::wstring subject = L"[길드 조사] 피해자 " + entry.victim + L" · ";
        if (entry.finding == WorldHistory::GuildFinding::Corroborated)
            m_systemMessages.Push(subject + L"유죄 · 도시 경비대에 사형 집행령이 전달됐습니다. 악명 +" +
                std::to_wstring(WorldHistory::GuildAssaultInfamy), SystemMessageKind::Status);
        else
            m_systemMessages.Push(subject + L"뒷받침할 직접 진술이 부족해 판단을 보류했습니다.",
                SystemMessageKind::Status);
        if (m_guildInvestigationDialogue && i == m_guildCase) ShowGuildCase();
    }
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
    if (m_districtWorld && m_cityExecution)
    {
        m_renderer.Rect(w-260*u,134*u,240*u,31*u,{.16f,.035f,.025f,.92f});
        m_renderer.Text(w-249*u,140*u,L"경비대 추격 · HP " + std::to_wstring(m_cavePlayerHp) + L"/" +
            std::to_wstring(m_playerStats.MaxHp()),{1,.66f,.51f,1},14*u,218*u);
    }

    if (m_dialogueNpc)
    {
        const float x = InteractionHud::DialogueX*u, inset=InteractionHud::DialogueInset*u;
        const float y = h-(InteractionHud::DialogueBottom+InteractionHud::DialogueHeight)*u;
        if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_dialogue_panel,x,y,w-2*x,InteractionHud::DialogueHeight*u,u))
            m_renderer.Rect(x,y,w-2*x,InteractionHud::DialogueHeight*u,{.035f,.045f,.06f,.97f});
        const std::wstring role = !m_crystalCave && m_dialoguePage ? L"인물 정보 · " + m_dialogueRole : m_dialogueRole;
        m_renderer.Text(inset,y+35*u,role,{1,.8f,.45f,1},17*u,w-2*inset);
        m_renderer.Text(inset,y+60*u,m_guildRankDialogue ? L"탐험가 등급 심사" : m_dialogueText,
                        {.95f,.93f,.86f,1},16*u,w-2*inset);
        if (m_crystalCave) DrawNightDialogue(u,y);
        else if (m_guildPartyDialogue) DrawGuildPartyDialogue(u,y);
        else if (m_guildInvestigationDialogue)
        {
            const auto &cases = m_worldHistory.GuildCases();
            std::wstring controls;
            if (!cases.empty() && cases[m_guildCase].CanRequestReview())
                controls += L"F 조사 요청 · ";
            if (m_guildCase > 0) controls += L"1 이전 사건 · ";
            if (m_guildCase+1 < cases.size()) controls += L"2 다음 사건 · ";
            m_renderer.Text(inset,y+125*u,controls+L"Esc 닫기",{.7f,.8f,.8f,1},13*u,w-2*inset);
        }
        else m_renderer.Text(inset,y+125*u,m_dialoguePage ? L"F / Esc 닫기" : L"F 인물 정보 · Esc 닫기",
                             {.7f,.8f,.8f,1},13*u,w-2*inset);
    }
    else if (NearDimensionPortal())
    {
        m_renderer.Rect(24 * u, h - 220 * u, w - 48 * u, 40 * u, {.035f, .07f, .11f, .96f});
        UiAssets::Draw(m_renderer,UiAssets::Asset::ui_interaction_keycap,24*u,h-220*u,40*u,40*u,u);
        m_renderer.Text(38*u,h-213*u,L"F",{.9f,.9f,.85f,1},18*u,20*u);
        const std::wstring portal = m_worldHistory.GuildWarrant() ? L"수배 중 · 포털 진입 금지" :
            TownHospitality::EntranceOpen(m_gameMinutes) ?
            (GuildBondActive() ? L"수정동굴 · 결속 파티와 함께 입장" : L"수정동굴 진입") :
            L"미궁 개방 " + TownHospitality::DateTime(TownHospitality::NextOpening(m_gameMinutes));
        m_renderer.Text(72 * u, h - 213 * u, portal, {.55f, .82f, 1, 1}, 18 * u, w - 104 * u);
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
                               : npc != m_npcs.end() && npc->occupation == NpcOccupation::Innkeeper ? L"F 숙박"
                               : npc != m_npcs.end() && npc->occupation == NpcOccupation::Cook ? L"F 식사 주문"
                               : m_districtWorld && npc != m_npcs.end() && npc->occupation == NpcOccupation::Investigator ? L"F 사건 기록"
                               : m_districtWorld && npc != m_npcs.end() && npc->occupation == NpcOccupation::GuildClerk ? L"F 파티 결성·결속"
                               : L"F 말 걸기";
        m_renderer.Text(screen.x - 45 * u, screen.y, prompt, {1, .85f, .4f, 1}, 17 * u, 260 * u);
    }
}
