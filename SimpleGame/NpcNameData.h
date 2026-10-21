#pragma once
#include "NpcSimulation.h"

// Reference spellings/eligibility and invented vocabulary are deliberately separate.
// Sources, exclusions and adaptation limits: NPC_NAMING.md / NPC_NOVEL_NAME_SOURCES.json.
// No biography/abilities are implied. Research metadata is offline, not loaded by the game.
namespace NpcNameData
{
struct Reference
{
    const wchar_t *name;
    NpcRace race;
    bool female;
    NpcOccupation occupation;
    BeastTribe tribe = BeastTribe::RedCat; // Ignored for non-beastmen.
};
inline constexpr Reference References[] = {
    {L"아이나르 프넬린", NpcRace::Barbarian, true, NpcOccupation::Explorer},
    {L"카락 파눈", NpcRace::Barbarian, false, NpcOccupation::Explorer},
    {L"카론 타르손", NpcRace::Barbarian, false, NpcOccupation::Explorer},
    {L"히쿠로드 무라드", NpcRace::Dwarf, false, NpcOccupation::Explorer},
    {L"밀튼 테테루드", NpcRace::Dwarf, false, NpcOccupation::Explorer},
    {L"티타나 아쿠라바", NpcRace::Dwarf, true, NpcOccupation::Explorer},
    {L"에르웬 포르나치 디 테르시아", NpcRace::Elf, true, NpcOccupation::Explorer},
    {L"다리아 위트엠버 디 테르시아", NpcRace::Elf, true, NpcOccupation::Explorer},
    {L"벨레그 슈시아 디 테르시아", NpcRace::Elf, false, NpcOccupation::Explorer},
    {L"미샤 칼스타인", NpcRace::Beastman, true, NpcOccupation::Explorer, BeastTribe::RedCat},
    {L"아브만 우리크프리트", NpcRace::Beastman, false, NpcOccupation::Explorer, BeastTribe::BlackBear},
    {L"브라운 로트밀러", NpcRace::Human, false, NpcOccupation::Explorer},
    {L"리올 워브 드왈키", NpcRace::Human, false, NpcOccupation::Mage},
    {L"아루아 레이븐", NpcRace::Human, true, NpcOccupation::Mage},
    {L"베르실 고울랜드", NpcRace::Human, true, NpcOccupation::Mage},
    {L"샤빈 에무어", NpcRace::Human, true, NpcOccupation::Administrator},
    {L"콜도 비르만", NpcRace::Human, false, NpcOccupation::Investigator},
    {L"제임스 엘크", NpcRace::Human, false, NpcOccupation::Judge},
    {L"마르코 토웨어", NpcRace::Human, false, NpcOccupation::Merchant},
    {L"페리톤 에리아보스티", NpcRace::Human, true, NpcOccupation::Priest},
    {L"스벤 파라브", NpcRace::Human, false, NpcOccupation::Paladin},
    {L"파알 크로비츠", NpcRace::Human, false, NpcOccupation::Paladin},
    // Novel-body additions: Korean spellings cross-checked separately; do not split aliases.
    {L"벡타 킬타우", NpcRace::Barbarian, false, NpcOccupation::Explorer},
    {L"에임버른 베르타 가르시아", NpcRace::Elf, false, NpcOccupation::Explorer},
    {L"제임스 칼라", NpcRace::Human, false, NpcOccupation::Explorer},
    {L"말멀른 파츠란", NpcRace::Human, false, NpcOccupation::Explorer},
    {L"멜터 펜드", NpcRace::Human, false, NpcOccupation::Explorer},
    {L"리어드 애쉬드", NpcRace::Human, false, NpcOccupation::Mage},
    {L"한스 아울록", NpcRace::Human, false, NpcOccupation::Mage},
    {L"카일 페브로스크", NpcRace::Human, false, NpcOccupation::Mage},
    {L"릭 앤던슨", NpcRace::Human, false, NpcOccupation::Administrator},
    {L"메리 제이나", NpcRace::Human, true, NpcOccupation::Administrator},
    {L"셰퍼드 램든", NpcRace::Human, false, NpcOccupation::Administrator},
    {L"라이린 에르시나", NpcRace::Human, true, NpcOccupation::Priest},
    {L"준", NpcRace::Human, false, NpcOccupation::Paladin}, // Renounced surname: Arshen.
};

// All vocabulary below is authored for this game, not an extracted original-world name list.
// Rows: human, barbarian, dwarf, elf, red cat, black bear, blue wolf, white rabbit.
inline constexpr const wchar_t *Male[8][32] = {
    {L"오스윈", L"베넷", L"칼리스", L"데릭", L"에드먼", L"펠릭스", L"가스톤", L"휴버트",
     L"이반", L"요리스", L"케빈", L"루시안", L"마티스", L"노엘", L"오르빈", L"파스칼",
     L"퀸틴", L"로데릭", L"실반", L"토비아스", L"울머", L"발렌트", L"월터", L"자비에르",
     L"세드릭", L"오웬", L"알프레드", L"레미", L"니콜라", L"브루노", L"이시도르", L"루퍼트"},
    {L"가론", L"토르반", L"브라크", L"울릭", L"가르돈", L"로칸", L"에르군", L"드라벤",
     L"오르칸", L"바르쿠", L"케르닥", L"두르만", L"테르가", L"하룬", L"자루크", L"크레보",
     L"모르간", L"브란토", L"타르군", L"그라크", L"로두바", L"카르모", L"오르발", L"헤르칸",
     L"누바크", L"드루칸", L"소르가", L"바쿠르", L"하르도", L"레크만", L"구르단", L"토바크"},
    {L"하쿠르", L"모르세", L"제투락", L"도르칸", L"그루덴", L"바스코", L"자라드", L"우르모",
     L"쿠르멕", L"달모르", L"보르샤", L"테르쿠", L"오스무", L"나르딕", L"마쿠토", L"로달",
     L"헤루반", L"브렘", L"가두르", L"키르토", L"볼테크", L"두마르", L"라코브", L"살무크",
     L"야르도", L"모그란", L"토메르", L"바르제", L"오쿠람", L"그레무", L"루도스", L"헤마크"},
    {L"엘리오스", L"세라니온", L"루에른", L"아실", L"테이르", L"아르네스", L"이오렐", L"실베른",
     L"페이리온", L"라우디스", L"네르윈", L"베일", L"오리센", L"유리에스", L"레아논", L"세이루",
     L"알티엔", L"미르엘", L"시온델", L"에이레스", L"루미온", L"타에린", L"노아실", L"일레온",
     L"라에실", L"아우렌", L"필리에르", L"케이온", L"메르시온", L"이네르", L"오르세일", L"리에스"},
    {L"루카슈", L"티보", L"마레크", L"니코", L"레온트", L"바스티", L"자크", L"레오스",
     L"시르코", L"단테", L"로미크", L"게일", L"아르토", L"테오반", L"유릭", L"카르스",
     L"에릭스", L"넬로", L"타미르", L"레나크", L"세바스", L"라즐로", L"밀로스", L"노르딕",
     L"키에르", L"빈센", L"사리크", L"오르페", L"페란", L"린코", L"바렌스", L"카밀로"},
    {L"보르만", L"그루벡", L"울바르", L"테르문", L"가르비크", L"루도반", L"브라구", L"오르마크",
     L"단브로", L"헤르문", L"쿠르반", L"드레모", L"발트로", L"고르벡", L"야르문", L"몰드릭",
     L"투르바", L"카르브", L"바르문", L"오그레프", L"제르바", L"그라문", L"로브릭", L"하르바",
     L"부르곤", L"베르마크", L"자르문", L"덴브로", L"오르굼", L"무르도", L"칼브렉", L"브레고"},
    {L"리카르", L"아스켈", L"세브란", L"울페", L"로이겐", L"케이란", L"레프", L"노르바",
     L"이제르", L"다이온", L"하스켄", L"베르코", L"카이르", L"루스칸", L"오스란", L"테르빈",
     L"잘코", L"브레인", L"모렌", L"키르발", L"루센", L"아르켄", L"세르보", L"티에르",
     L"일칸", L"리엔크", L"바스란", L"케르온", L"오르신", L"타이넬", L"유르칸", L"프레온"},
    {L"루이넬", L"에밀로", L"네비", L"유노스", L"시엘로", L"미셀", L"로이안", L"테니르",
     L"이벤", L"페리오", L"라니엘", L"노아르", L"세이노", L"아리온", L"휴엘", L"리네스",
     L"도미엘", L"오렐", L"루세오", L"니에르", L"테오린", L"레비오", L"에리노", L"마리오스",
     L"유리엔", L"나벨", L"시네오", L"벨리오", L"이오니", L"라피엘", L"소리안", L"네오스"},
};
inline constexpr const wchar_t *Female[8][32] = {
    {L"아델린", L"브리지트", L"클로에", L"도리스", L"에스텔", L"플로라", L"그웬", L"헬렌",
     L"이사벨", L"요한나", L"클라라", L"루이즈", L"마르타", L"노라", L"오틸리아", L"페트라",
     L"로잘린", L"사비나", L"테레즈", L"우르슬라", L"비비엔", L"위노나", L"이본", L"제니아",
     L"아녜스", L"베아트리체", L"셀리아", L"델라", L"에블린", L"프리다", L"기젤라", L"릴리안"},
    {L"아르카", L"브레나", L"셀라크", L"오르나", L"가르마", L"루다", L"에르카", L"타르네",
     L"바르샤", L"그레카", L"두르나", L"헤르가", L"로마크", L"키르바", L"자르다", L"토르카",
     L"울가", L"메르나", L"브라니", L"세르카", L"나르바", L"카라드", L"오르가", L"레두나",
     L"하르마", L"드레나", L"보르카", L"자카르", L"테루나", L"구르마", L"라브나", L"마르카"},
    {L"미타라", L"오르카나", L"바스라", L"토메아", L"그루나", L"다르미", L"헤르샤", L"쿠마리",
     L"베르카", L"우르다", L"카타르", L"라모나", L"모레타", L"지르나", L"알바", L"브레카",
     L"루메르", L"보르네", L"테르미", L"가라나", L"니르타", L"사르바", L"키마라", L"드로사",
     L"오스미", L"달리아크", L"하르니", L"자무라", L"브리토", L"메르카", L"노르마", L"벨두라"},
    {L"에일라", L"실베리아", L"루미엘", L"아르세나", L"리아네", L"유실리아", L"네르샤", L"테이리아",
     L"메이린", L"라시엔", L"이오리아", L"세레아", L"나이벨", L"페일린", L"오르시에", L"베르네아",
     L"루네실", L"이리스엘", L"아엘리", L"시리아네", L"레아실", L"타니엘", L"미리세", L"실로아",
     L"에우리아", L"아니레", L"로아린", L"네이샤", L"유리아넬", L"레이실", L"베아네", L"일리아스"},
    {L"밀레나", L"카리사", L"니샤", L"벨라", L"로미아", L"자네트", L"세니아", L"티아나",
     L"루치아", L"레베카", L"사리나", L"네리아", L"카밀라", L"레티아", L"엘시", L"마레아",
     L"키리아", L"비올라", L"테리사", L"라미아", L"오렐라", L"이베나", L"줄리에", L"노비아",
     L"세라피", L"리셀", L"타미아", L"베리나", L"라제트", L"에비아", L"모니카", L"니베트"},
    {L"보르마", L"그레타나", L"울바", L"테르샤", L"가르비아", L"루도라", L"브라가", L"오르미나",
     L"단브라", L"헤르미", L"쿠르바", L"드레마", L"발토라", L"고르나", L"야르미", L"몰드라",
     L"투르마", L"카르비", L"바르메아", L"오그리나", L"제르마", L"그라미", L"로브라", L"하르비",
     L"부르나", L"베르미아", L"자르미", L"덴브라", L"오르구나", L"무르다", L"칼브라", L"브레가"},
    {L"리케아", L"아스릴", L"세브리아", L"울피아", L"로이나", L"케이라", L"레비카", L"노르샤",
     L"이제나", L"다이아", L"하스리아", L"베르시아", L"카이라", L"루스티아", L"오스리", L"테르비아",
     L"잘리아", L"브레이아", L"모레인", L"키르벨", L"루세나", L"아르키아", L"세르비", L"티에나",
     L"일카나", L"리엔나", L"바스리아", L"케리온", L"오르시나", L"타이네", L"유르카", L"프레아"},
    {L"루이네", L"에밀리나", L"네비아", L"유노아", L"시엘라", L"미시엘", L"로이나엘", L"테니아",
     L"이베르나", L"페리나", L"라니에", L"노아린", L"세이네", L"아리엘라", L"휴리아", L"리네아",
     L"도미아", L"오렐리", L"루세아", L"니에라", L"테오리아", L"레비나", L"에리네", L"마리엘라",
     L"유리네", L"나벨라", L"시네아", L"벨리아", L"이오나", L"라피나", L"소리엘", L"네오라"},
};
inline constexpr const wchar_t *Family[8][32] = {
    {L"애슈포드", L"브렌트", L"코르벨", L"더닝", L"에버렛", L"팔머", L"그레인", L"하트웰",
     L"잉그램", L"제닝스", L"케슬러", L"렌윅", L"모건트", L"네스빗", L"오스터", L"페어차일드",
     L"로크웰", L"소렐", L"트렌치", L"언더힐", L"베일리", L"윈더미어", L"제퍼스", L"하틀리",
     L"베르니에", L"포셔", L"루소", L"델마르", L"메이필드", L"브래넌", L"하크니스", L"래드클리프"},
    // Barbarian parents are selected from the same-sex personal-name row instead of this row.
    {L"가론", L"토르반", L"브라크", L"울릭", L"가르돈", L"로칸", L"에르군", L"드라벤",
     L"오르칸", L"바르쿠", L"케르닥", L"두르만", L"테르가", L"하룬", L"자루크", L"크레보",
     L"모르간", L"브란토", L"타르군", L"그라크", L"로두바", L"카르모", L"오르발", L"헤르칸",
     L"누바크", L"드루칸", L"소르가", L"바쿠르", L"하르도", L"레크만", L"구르단", L"토바크"},
    {L"아쿠룸", L"테루마드", L"로므카", L"무르자", L"케도르", L"바라툼", L"오조르", L"두메락",
     L"그리마크", L"헤르쿠드", L"라무르", L"토바르", L"마르쿠네", L"올카브", L"베로툼", L"쿠르샤드",
     L"기드로", L"모르카루", L"로타젬", L"사르코드", L"바두메", L"알쿠라", L"테고룸", L"우르메크",
     L"드라무드", L"헤로칸", L"볼쿠름", L"카루자", L"메두락", L"오르투마", L"자르쿠드", L"루메타"},
    {L"실바네 디 아르세아", L"오르티스 르 에일리아", L"레미아 디 루센", L"에르시온 르 탈리아",
     L"위스렌 디 네실", L"아메리 르 이오리아", L"라에른 디 팔라스", L"모르실 르 아세니아",
     L"베일라 디 오르테아", L"테르니 르 시엘", L"나이리스 디 에실란", L"루세르 르 베리아",
     L"실리아 디 라네스", L"로에른 르 이실라", L"아우네 디 메르시아", L"에일리스 르 타루엔",
     L"이네라 디 소리아", L"페르니 르 오르실", L"아리센 디 웨일라", L"유세르 르 네이샤",
     L"세이론 디 아르벨", L"미에르 르 리네스", L"오리아 디 테르넬", L"필로에 르 에네아",
     L"나에실 디 루메리아", L"테이아 르 아실", L"레우린 디 바니아", L"시에른 르 오리아스",
     L"아엔 디 실바리아", L"메리온 르 아르쉘", L"네우라 디 이르센", L"라시에 르 베일리아"},
    {L"칼베르트", L"로젠펠트", L"네르하임", L"베르클라스", L"슈렌츠", L"아르셰른", L"메르바흐", L"프리셀",
     L"린델크", L"하이네스", L"토르벨", L"바르셰트", L"세르하임", L"에덴츠", L"노이펠", L"라벤크",
     L"키르셸", L"볼프리트", L"그렌하우스", L"마르텐크", L"레베른", L"슈트리아", L"포르벨", L"에르셸",
     L"티르베크", L"알트로스", L"벨젠", L"코르펠", L"나르하임", L"제르바흐", L"레첸", L"루덴츠"},
    {L"우르크발트", L"보르그리프", L"헤른가르트", L"루드바르크", L"쿠르그론", L"발트문트", L"그라벤호르", L"오르크하임",
     L"드루겐", L"바르크헤른", L"몰트가르", L"자르크문트", L"루벤그라드", L"그룬베르크", L"호르크만", L"덴브리크",
     L"모르그라프", L"쿠른발크", L"에르그문트", L"볼크헤른", L"하르그로트", L"토르크벤", L"나르그론", L"브라운가르",
     L"올트베르크", L"그로문트", L"제른바크", L"우르겐발", L"드렌호르", L"바르크로트", L"루그헤른", L"고르마르크"},
    {L"아스펠", L"노르바이스", L"케르빈", L"루센발", L"이르하겐", L"베르실크", L"타르젠", L"오르키스",
     L"헤스벨", L"프레하임", L"키르나스", L"울펜로트", L"라이트렌", L"모르베스", L"세이벨", L"제르카스",
     L"노이렌", L"바르쉘", L"에르벤스", L"테르카인", L"루베크", L"하이르스", L"게르발", L"아센크",
     L"리첸베르", L"오스키르", L"칼레브", L"유르겐트", L"프레젠", L"넬바이스", L"베르케스", L"티르쉘"},
    {L"루미에르", L"세이벨린", L"니베르", L"아르비엘", L"레노아", L"에이린스", L"미르넬", L"테리온느",
     L"벨루아르", L"오리네스", L"라비엔느", L"페리에", L"유니벨", L"네리앙", L"시엘리", L"도르네아",
     L"이오렐", L"메리벨", L"라피네스", L"로이넬", L"아르네오", L"에실린", L"레비에르", L"노엘린",
     L"비오네", L"세레빈", L"테니엘", L"루세린", L"아미에르", L"네오린", L"일레아", L"유리에르"},
};

enum class Register { Everyday, Scholarly, Civic, Temple, Trade, Martial };
// Additional first names, not caste surnames or claims that one's occupation determines one's birth name.
inline constexpr const wchar_t *ProfessionalMale[5][8] = {
    {L"아드리엘", L"엘로이", L"페르디안", L"카시미르", L"에우겐", L"레오폴트", L"세베리안", L"유스티안"},
    {L"알베르", L"클레멘트", L"프란츠", L"귀스타브", L"헤르만", L"빅토르", L"모리스", L"루시우스"},
    {L"아벨", L"베네딕트", L"도미니크", L"에라스무스", L"요아힘", L"라파엘", L"사무엘", L"테오도르"},
    {L"베르트", L"조나스", L"리오", L"피에르", L"레너드", L"토마", L"올리버", L"안셀"},
    {L"가브렉", L"로스턴", L"카스파르", L"하겐", L"알라릭", L"트리스탄", L"발트", L"레지스"},
};
inline constexpr const wchar_t *ProfessionalFemale[5][8] = {
    {L"아드리아", L"엘로이즈", L"페르디아", L"카시미라", L"에우제니", L"레오노라", L"세베리나", L"유스티나"},
    {L"알베르타", L"클레망스", L"프란시스", L"귀네비아", L"헤르미네", L"빅토리아", L"모린", L"루실"},
    {L"아벨린", L"베네딕타", L"도미니카", L"에라스미아", L"요아나", L"라파엘라", L"사무엘라", L"테오도라"},
    {L"베르티나", L"조안", L"리오나", L"피에리나", L"레오니", L"토마신", L"올리비아", L"안셀라"},
    {L"가브리아", L"로스타", L"카스파라", L"하겐나", L"알라리카", L"트리스타", L"발테아", L"레지나"},
};
}
