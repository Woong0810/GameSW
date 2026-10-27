# 원작·스토리 배경 기반 UI 스킨 v001

**배치 기록용 이전 버전:** 현재 정보창·상점은 아이콘 클릭/호버 방식으로 변경되었다. 새 적용 기준은 [v002](../v002/README.md)와 그 manifest다. 아래의 3열 정보창·목록형 상점 배치 안내는 현재 기능에 적용하지 않는다. v002가 명시적으로 참조하는 낡은 자원 바 등 공용 이미지 15장은 계속 사용한다.

2026-10-27. **적용 대상 이미지 26장**: 창·패널 8장, 버튼·탭·슬롯·목록·스크롤·키 표시 13장, 자원 바 부품 5장. 각 파일은 내장 `image_gen`으로 만든 개별 RGBA PNG다. 게임 코드·빌드·실행·실제 UI 적용은 수행하지 않았다.

## 시각 기준과 사용자 수정

시각 기준은 《게임 속 바바리안으로 살아남기》의 미궁 생존·라프도니아 분위기와 프로젝트의 스토리 배경이다. 기존 아이템 아이콘에 맞추는 것을 제작 기준에서 제외하라는 사용자 지시를 반영했다. 로컬 원작 참고 자료의 실용적인 철제 장비·가죽·석조 도시 분위기를 바탕으로 낡은 철, 소량의 황동, 어두운 청회색 읽기 영역을 구성했다. 이 디자인은 게임용 창작 UI이며 원작에서 확인한 공식 UI의 복원본이 아니다.

사용자가 처음의 HP·기력·포만감·내구도 바가 너무 선명하다고 지적하여 네 채움 이미지를 모두 **채도가 낮고 빛이 바랜 무광 안료·가죽 질감**으로 수정했다. 적용 대상은 `bars/*_worn.png`다. 이전 선명한 4장과 메시지창 이전 시안 1장은 `drafts/`에 보관했으며 게임 적용 대상에서 제외한다.

## 지속 업데이트와 파일 선택

상위 [공용 자산 폴더 안내](../../README.md)에 따라 이 폴더도 이미지 추가·수정 때마다 지속적으로 업데이트한다. 적용 작업은 매번 루트 안내·[manifest.json](manifest.json)을 확인하고 이전 적용 자산과 대조한다. 아이템 아이콘 `../../v001/`과 이 UI 스킨은 함께 쓰는 별도 팩이며 서로 대체하는 버전이 아니다.

`manifest.json`의 안정된 `id`를 기준으로 `file`이 가리키는 파일을 사용한다. ID와 파일명이 항상 같지는 않다. 특히 `ui_bar_fill_hp`의 실제 파일은 `bars/ui_bar_fill_hp_worn.png`다. 폴더를 재귀 검색해 PNG를 전부 게임에 넣으면 `drafts/` 시안까지 섞이므로 manifest의 선정본 26장만 사용한다. 전체 실제 생성 프롬프트와 편집 참조도 manifest에 기록했다.

## 다른 작업에서 적용할 때

- PNG 로딩은 기존 `PrototypeUiImage.cpp`의 WIC/RGBA 로더와 텍스처 캐시를 재사용할 수 있다.
- 원본 캔버스에는 투명 여백이 있으며 파일별 원본 크기·종횡비가 서로 다르다. `intended_display_size`는 기존 레이아웃에서 참고한 표시 크기이지 생성 원본 크기나 보장된 클릭 영역이 아니다.
- 현재 `UiImage`는 원본 전체를 비율 유지로 맞추므로, 좁은 HP 바나 버튼에 그대로 넣으면 투명 여백 때문에 작게 보일 수 있다. 별도 적용 작업에서 여백을 정리한 게임용 파생본을 만들거나 소스 UV 영역을 지정해야 한다. `validation.json`의 `sampled_visible_bounds`는 알파 128 이상을 4px 간격으로 조사한 대략적인 보이는 영역이며, 정확한 재단/히트 박스 값으로 확정하지 않는다.
- 크기가 다른 버튼·목록 행·패널에 재사용할 때는 모서리를 고정하는 9분할 확대(9-slice) 또는 대상 비율에 맞춘 파생본을 권장한다. 현재 렌더러에 소스 영역·9분할·채움 클리핑이 구현되어 있다고 가정하지 않는다. 이 작업에서는 해당 코드를 변경하지 않았다.
- 인벤토리 창의 세 구획은 왼쪽 캐릭터/장비, 가운데 상태/소지품, 오른쪽 목록/설명 용도다. 최종 적용에서는 실제 그림의 구획과 `InventoryUi::Layout`의 그리기·클릭 좌표를 함께 정렬한다. 생성된 테두리를 기존 좌표에 픽셀 단위로 일치한다고 취급하지 않는다.
- 상점 창은 제목 영역·상품 목록을 얹는 본문·하단 행동 영역을 제공한다. 구매/판매, 장비 수리, 환전 확인창은 공용 버튼·목록 행·팝업을 조합한다.
- 숫자·한글·가격·키 이름·수량·등급·선택 테두리 안의 내용은 게임에서 그린다. 이미지에는 고정 텍스트나 캐릭터·상품·실제 지도를 넣지 않았다.
- 창·일반 슬롯의 내부는 어두운 불투명 바탕이다. 지도 틀과 자원 바 틀의 내부 구멍은 투명하다. 지도나 자원 채움은 틀 아래에 그린다.
- 자원 바는 어두운 빈 트랙 → 현재/최대 비율만큼 자른 `_worn` 채움 → 공용 테두리 → 게임 글자 순서로 조합한다. HP 0이면 채움을 그리지 않는다. 채움 이미지를 통째로 가운데 축소해 비율을 표현하지 않는다. 몬스터 HP에도 HP 채움과 공용 틀을 작게 재사용할 수 있다.
- 기력은 현재 최대치 표시만 있고 소모·회복 기능은 미구현이다. 기력 이미지 준비가 새 게임 규칙의 구현을 뜻하지 않는다. 상태·시설 기능의 최신 상태는 관련 코드와 `CITY_SERVICE_REVIEW.md`를 확인한다.
- 게임용 파생본은 패널의 실제 표시 크기와 대상 해상도를 기준으로 만들고, 작은 버튼·슬롯은 축소하거나 아틀라스로 묶어 메모리를 줄인다. 생성 원본은 보존한다. 실행 파일 옆 리소스 복사 항목도 적용 작업에서 연결한다.

## 파일 목록

| 용도 | 안정 ID | 적용 파일 | 참고 표시 크기 |
| --- | --- | --- | --- |
| 인벤토리 창 바탕 | `ui_inventory_window` | [panels/ui_inventory_window.png](panels/ui_inventory_window.png) | 1200x550 |
| 상점·수리 창 바탕 | `ui_shop_window` | [panels/ui_shop_window.png](panels/ui_shop_window.png) | 1020x540 |
| 아이템 설명·확인 팝업 바탕 | `ui_tooltip_panel` | [panels/ui_tooltip_panel.png](panels/ui_tooltip_panel.png) | 400x240 |
| NPC 대화창 바탕 | `ui_dialogue_panel` | [panels/ui_dialogue_panel.png](panels/ui_dialogue_panel.png) | 980x180 |
| 플레이어 HUD 바탕 | `ui_hud_status_panel` | [panels/ui_hud_status_panel.png](panels/ui_hud_status_panel.png) | 360x160 |
| 시스템 메시지창 바탕 | `ui_message_log_panel` | [panels/ui_message_log_panel_clean.png](panels/ui_message_log_panel_clean.png) | 480x180 |
| 지도 테두리 | `ui_map_frame` | [panels/ui_map_frame.png](panels/ui_map_frame.png) | 760x760 |
| 획득·경고 알림 바탕 | `ui_notification_banner` | [panels/ui_notification_banner.png](panels/ui_notification_banner.png) | 620x90 |
| 공용 버튼 기본 | `ui_button_normal` | [controls/ui_button_normal.png](controls/ui_button_normal.png) | 240x48 |
| 공용 버튼 마우스 오버 | `ui_button_hover` | [controls/ui_button_hover.png](controls/ui_button_hover.png) | 240x48 |
| 공용 버튼 누름 | `ui_button_pressed` | [controls/ui_button_pressed.png](controls/ui_button_pressed.png) | 240x48 |
| 공용 버튼 비활성 | `ui_button_disabled` | [controls/ui_button_disabled.png](controls/ui_button_disabled.png) | 240x48 |
| 탭 비선택 | `ui_tab_inactive` | [controls/ui_tab_inactive.png](controls/ui_tab_inactive.png) | 180x36 |
| 탭 선택 | `ui_tab_active` | [controls/ui_tab_active.png](controls/ui_tab_active.png) | 180x36 |
| 아이템·장비 슬롯 기본 | `ui_item_slot` | [controls/ui_item_slot.png](controls/ui_item_slot.png) | 44x44 |
| 아이템·장비 슬롯 선택 | `ui_item_slot_selected` | [controls/ui_item_slot_selected.png](controls/ui_item_slot_selected.png) | 44x44 |
| 상점·장비 목록 행 기본 | `ui_list_row` | [controls/ui_list_row.png](controls/ui_list_row.png) | 980x48 |
| 상점·장비 목록 행 선택 | `ui_list_row_selected` | [controls/ui_list_row_selected.png](controls/ui_list_row_selected.png) | 980x48 |
| 스크롤 트랙 | `ui_scroll_track` | [controls/ui_scroll_track.png](controls/ui_scroll_track.png) | 16x240 |
| 스크롤 손잡이 | `ui_scroll_thumb` | [controls/ui_scroll_thumb.png](controls/ui_scroll_thumb.png) | 16x48 |
| 자원 바 공용 테두리 | `ui_resource_bar_frame` | [bars/ui_resource_bar_frame.png](bars/ui_resource_bar_frame.png) | 320x28 |
| HP 바 채움 | `ui_bar_fill_hp` | [bars/ui_bar_fill_hp_worn.png](bars/ui_bar_fill_hp_worn.png) | 300x16 |
| 기력 바 채움 | `ui_bar_fill_stamina` | [bars/ui_bar_fill_stamina_worn.png](bars/ui_bar_fill_stamina_worn.png) | 300x16 |
| 포만감 바 채움 | `ui_bar_fill_satiety` | [bars/ui_bar_fill_satiety_worn.png](bars/ui_bar_fill_satiety_worn.png) | 300x16 |
| 내구도 바 채움 | `ui_bar_fill_durability` | [bars/ui_bar_fill_durability_worn.png](bars/ui_bar_fill_durability_worn.png) | 300x16 |
| 상호작용 키 표시 바탕 | `ui_interaction_keycap` | [controls/ui_interaction_keycap.png](controls/ui_interaction_keycap.png) | 40x40 |

## 검증 자료

[validation.json](validation.json)에 원본 크기, 알파 표본, 지도/바 틀의 중심 알파, 보이는 영역 표본, SHA-256과 파일 크기를 기록한다. 생성 결과의 모양과 빈 내용 영역을 시각적으로 확인했다. 생성 원본은 일부 최외곽에 알파 1/255의 거의 투명한 픽셀을 포함할 수 있으며 원본 알파를 유지한다. 실제 게임에서의 배치·한글 가독성·클릭 범위·자원 변화 표시는 사용자가 빌드 후 확인해야 한다.

선정본 26장은 모두 RGBA PNG이며 알파 0인 배경과 거의 불투명한 물체 표본이 있다. 지도 틀과 자원 바 틀의 중심 알파는 0이며, 원본 최대 변은 현재 로더의 소스 제한 4096px 이하다. 파일 내용 중복은 없다. 선정본 원본 용량은 약 28.85MiB다. [자원 바 수정 검사](bar_revision_validation.json)에서는 네 `_worn` 채움 모두 이전 시안보다 표본 평균 채도가 낮음을 확인했다. 이는 이미지 파일 검사이며 C++ 실행·게임 화면 확인이 아니다.
