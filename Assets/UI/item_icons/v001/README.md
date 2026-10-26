# 인벤토리·상점 아이콘 v001

2026-10-27. **42장, 개별 투명 PNG, 원본 1254×1254 RGBA.** 내장 `image_gen`으로 생성했다. 게임 코드·빌드·실행·리소스 연결은 이 작업의 범위가 아니다.

기존 바바리안 초상화와 로컬 원작 참고 자료의 웹툰풍 선, 절제된 명암, 강철·가죽·황동 재료를 기준으로 제작했다. 생성 결과의 재질 질감은 품목 그림에 남기고, 빈 슬롯은 회색으로 단순화했다. 원작 개별 아이템의 정확한 외형을 복원했다고 주장하지 않는다. 포션 병의 등급별 형태, 화폐 문양, 횃불 코어 등은 게임용 시각 각색이다.

## 다른 작업에 전달할 내용

- 상위 `Assets/UI/item_icons/`는 앞으로 이미지 생성·추가·수정 때마다 지속적으로 업데이트되는 공용 자산 폴더다. 적용 작업을 시작할 때마다 [기준 폴더 안내](../README.md)의 현재 적용 기준과 해당 버전의 README·manifest.json을 확인하고, 마지막 적용 이후 추가·수정된 자산을 대조한다.
- 이 폴더의 PNG는 생성 원본이다. 실제 게임에 적용할 때는 128px/256px 축소본이나 아틀라스를 별도로 만들어 GPU 메모리 사용을 줄인다. 원본을 덮어쓰지 않는다.
- [manifest.json](manifest.json)에 한글 이름, 안정된 영문 ID, 상대 파일 경로, 기존 코드 대응, 실제 사용한 전체 프롬프트가 있다. [validation.json](validation.json)은 파일 크기·SHA-256·알파 표본·외곽 알파 검사 결과다.
- 물품 재고/등급/가격은 그림에 포함하지 않았다. 숫자와 선택·비활성·내구도 상태의 색상은 UI에서 별도로 표시한다.
- `currency_magic_stone.png`는 1~9등급 공통이다. 현재 코드의 공통 붉은 마석 색을 유지하고 등급별 미확인 색을 창작하지 않았다. 현재 실제 드롭은 9등급이며, 8등급은 시작 테스트 소지품으로 존재한다.
- 횃불은 같은 물품의 두 상태다. `item_magic_torch_unlit.png`는 미사용 재고/꺼짐, `item_magic_torch_lit.png`는 켜짐 표시에 쓴다. 꺼짐 버전은 켜짐 그림의 불빛만 바꾸어 생성했다.
- `reserved/`의 다섯 품목은 현재 판매·사용 코드가 없다. 자산 준비가 기능 구현을 뜻하지 않는다.
- `slots/`는 비어 있는 칸의 표시다. 투구·갑옷·장갑·신발·장신구를 구매 가능한 새 장비로 추가한 것이 아니다.
- 신전·여관·연금술 등 기관 기능은 추가하지 않았다. 최신 상태는 프로젝트 루트의 `CITY_SERVICE_REVIEW.md`를 따른다.

## 검사 범위와 적용 시 주의

42개 PNG의 이름·존재·중복, 정사각형 32비트 RGBA 여부, 투명/거의 불투명(알파 250 이상) 표본을 검사했다. 모든 파일에 알파 0인 배경과 알파 250 이상인 물체 표본이 있다. 표본 최대 알파는 39장이 255, 3장(켜진 횃불·강철 망치·마법 상점)이 254다. 모든 생성 결과를 시각적으로 확인했다. 생성 원본 중 일부의 최외곽에는 알파 1/255의 거의 투명한 픽셀이 있다. 이를 잘린 물체로 판정하거나 원본 알파를 임의 변경하지 않았으며, 정확한 값은 검사 기록에 남겼다. C++ 빌드·게임 실행·게임 화면에서의 축소 가독성 검증은 수행하지 않았다.

## 소모품·도구 — 11장 (품목 10종 + 횃불 상태 1종)

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 하급 회복 포션 | [item_potion_minor.png](items/item_potion_minor.png) | `TownGoods::Id::MinorPotion` |
| 중급 회복 포션 | [item_potion_standard.png](items/item_potion_standard.png) | `TownGoods::Id::StandardPotion` |
| 상급 회복 포션 | [item_potion_high.png](items/item_potion_high.png) | `TownGoods::Id::HighPotion` |
| 돌빵 | [item_rock_bread.png](items/item_rock_bread.png) | `TownGoods::Id::RockBread` |
| 육포 | [item_jerky.png](items/item_jerky.png) | `TownGoods::Id::Jerky` |
| 약초 | [item_herb.png](items/item_herb.png) | `TownGoods::Id::Herb` |
| 붕대 | [item_bandage.png](items/item_bandage.png) | `TownGoods::Id::Bandage` |
| 마법 횃불 (켜짐) | [item_magic_torch_lit.png](items/item_magic_torch_lit.png) | `TownGoods::Id::MagicTorch / lit` |
| 나침반 | [item_compass.png](items/item_compass.png) | `TownGoods::Id::Compass` |
| 회중시계 | [item_pocket_watch.png](items/item_pocket_watch.png) | `TownGoods::Id::PocketWatch` |
| 마법 횃불 (꺼짐) | [item_magic_torch_unlit.png](items/item_magic_torch_unlit.png) | `TownGoods::Id::MagicTorch / unlit` |

## 장비 — 7장

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 바바리안 강철 도끼 | [gear_steel_axe.png](equipment/gear_steel_axe.png) | `PlayerStatus::GearId::Axe` |
| 바바리안 강철 메이스 | [gear_steel_mace.png](equipment/gear_steel_mace.png) | `PlayerStatus::GearId::Mace` |
| 바바리안 강철 망치 | [gear_steel_hammer.png](equipment/gear_steel_hammer.png) | `PlayerStatus::GearId::Hammer` |
| 바바리안 강철 검 | [gear_steel_sword.png](equipment/gear_steel_sword.png) | `PlayerStatus::GearId::Sword` |
| 바바리안 강철 창 | [gear_steel_spear.png](equipment/gear_steel_spear.png) | `PlayerStatus::GearId::Spear` |
| 철제 방패 | [gear_iron_shield.png](equipment/gear_iron_shield.png) | `PlayerStatus::GearId::IronShield` |
| 강철 방패 | [gear_steel_shield.png](equipment/gear_steel_shield.png) | `PlayerStatus::GearId::SteelShield` |

## 마석·화폐 — 2장

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 마석 (등급 공통) | [currency_magic_stone.png](currency/currency_magic_stone.png) | `MagicStoneItem / grades 1–9 shared` |
| 스톤 (화폐) | [currency_stone_wallet.png](currency/currency_stone_wallet.png) | `PlayerInventory::Stones` |

## 예비 탐험 물품 — 5장 / 현재 미등록

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 수통 | [reserve_waterskin.png](reserved/reserve_waterskin.png) | `not registered` |
| 배낭 | [reserve_backpack.png](reserved/reserve_backpack.png) | `not registered` |
| 담요 | [reserve_blanket.png](reserved/reserve_blanket.png) | `not registered` |
| 밧줄 | [reserve_rope.png](reserved/reserve_rope.png) | `not registered` |
| 소독약 | [reserve_antiseptic.png](reserved/reserve_antiseptic.png) | `not registered` |

## 빈 장비 슬롯 — 9장 / 장비 칸 12개 공용

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 투구 빈 슬롯 | [slot_head.png](slots/slot_head.png) | `equipment slot 0` |
| 갑옷 빈 슬롯 | [slot_body.png](slots/slot_body.png) | `equipment slot 1` |
| 장갑 빈 슬롯 | [slot_hands.png](slots/slot_hands.png) | `equipment slot 2` |
| 주무기 빈 슬롯 | [slot_main_hand.png](slots/slot_main_hand.png) | `equipment slot 3` |
| 신발 빈 슬롯 | [slot_feet.png](slots/slot_feet.png) | `equipment slot 4` |
| 보조 빈 슬롯 | [slot_off_hand.png](slots/slot_off_hand.png) | `equipment slot 5` |
| 목걸이 빈 슬롯 | [slot_necklace.png](slots/slot_necklace.png) | `equipment slot 6` |
| 반지 빈 슬롯 (두 슬롯 공용) | [slot_ring.png](slots/slot_ring.png) | `equipment slots 7,8` |
| 장신구 빈 슬롯 (세 슬롯 공용) | [slot_accessory.png](slots/slot_accessory.png) | `equipment slots 9,10,11` |

## 상태 표시 — 4장

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 출혈 | [status_bleeding.png](status/status_bleeding.png) | `PlayerAilments::Kind::Bleeding` |
| 마비독 | [status_paralytic_poison.png](status/status_paralytic_poison.png) | `PlayerAilments::Kind::ParalyticPoison` |
| 허기 | [status_hunger.png](status/status_hunger.png) | `PlayerSurvival::Hunger` |
| 장비 내구도 0 | [status_broken_equipment.png](status/status_broken_equipment.png) | `equipment durability zero` |

## 상점 분류 — 4장

| 한글 이름 | 파일 | 대응 대상 |
| --- | --- | --- |
| 식료품점 | [shop_food.png](shops/shop_food.png) | `ShopKind::Food` |
| 잡화점 | [shop_supplies.png](shops/shop_supplies.png) | `ShopKind::Supplies` |
| 마법 상점 | [shop_magic.png](shops/shop_magic.png) | `ShopKind::Magic` |
| 장비 상점 | [shop_equipment.png](shops/shop_equipment.png) | `ShopKind::Equipment` |
