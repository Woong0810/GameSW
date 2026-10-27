# 현재 아이콘·호버 UI 대응 스킨 v002

2026-10-27. **새 이미지 17장 + 변경 없는 공용 이미지 15장 = 적용 목록 32장.** 내장 `image_gen`으로 생성했다. v001에서 사용한 3열 정보창·목록형 상점을 현재 기능에 맞춰 교체한다. 게임 코드·빌드·게임 실행·UI 적용은 수행하지 않았다.

원작과 스토리 배경의 미궁 생존·라프도니아 분위기를 우선해 낡은 철·절제된 황동·어두운 읽기 영역으로 제작했다. 원작의 공식 UI를 그대로 복원했다고 주장하지 않는다.

## 확인한 기능 변경

`INVENTORY_UI.md`, `InventoryUiLayout.h`, `TownServiceUi.h`, `PrototypeInventoryHud.cpp`, `PrototypeEconomy.cpp`의 현재 내용과 변경 커밋 `3ab61b6`을 기준으로 제작했다. 파일 지문은 [layout_source_hashes.json](layout_source_hashes.json), 정확한 논리 좌표와 동작은 [layout_contract.json](layout_contract.json)에 기록했다. 화면을 실행해 확인한 결과가 아니라 소스와 문서 확인 결과다.

| 항목 | v002가 따르는 현재 구조 |
| --- | --- |
| 정보창 | 628×550, 왼쪽 캐릭터·장비 / 오른쪽 상태·소지품의 2열 |
| 단독 열기 | Tab으로 정보창 하나를 중앙 배치 |
| 서비스 동시 열기 | 정보창 628 + 간격 16 + 서비스 516 = 가로 1160, 높이 550 |
| 소지품 | 44×44 셀, 48 간격의 5×4 격자, 20개씩 페이지 표시 |
| 상품 | 80×64 셀, 가로 96·세로 76 간격의 5×4 격자 |
| 착용 슬롯 | 52×44 셀 12개, 아이콘 클릭 해제 |
| 구매·판매 | 104×34 모드 탭, 상품 아이콘 1클릭당 1개 거래; 거래 확인 버튼 없음 |
| 세부 능력치 | 캐릭터 영역의 324×398 덮개로 전환, 최대 10개 행, 영역 휠 스크롤 |
| 상세 정보 | 호버 툴팁: 너비 360, 높이 24 + 20×줄 수, 최대 18줄 |
| 대장간 | 주무기·방패 아이콘 2개, 호버 수리비·클릭 완전 수리; 수리 확인 버튼 없음 |
| 환전소 | 왼쪽 마석으로 등급 선택, 전체 선택 및 환전 확인 버튼은 유지 |
| 닫기 | 정보창 상단의 44×28 Tab 버튼 하나로 두 창을 함께 닫기 |

수량·가격·내구도·실제 아이콘·캐릭터·+/-·Tab 글자는 게임에서 그린다. 배경 PNG에 격자나 클릭 대상은 굽지 않았으며, 셀 이미지를 현재 좌표에 반복 배치하는 방식이다. 이미지 제작이 새로운 거래나 시설 기능을 추가한 것은 아니다.

## 현재 적용 기준과 유지한 이미지

[공용 폴더 안내](../../README.md)와 [catalog.json](../../catalog.json)의 UI 기준은 v002다. 이 폴더의 [manifest.json](manifest.json)이 적용 대상 전체 32장을 정의한다. `new_v002` 17장은 이 폴더의 PNG이며, `reused_v001_unchanged` 15장은 `../v001/`의 실제 파일을 참조한다. v001 폴더를 삭제하거나 새 폴더만 복사하면 공용 이미지가 빠지므로 manifest의 `file`을 경로 기준으로 사용한다.

이전 요청으로 수정한 HP·기력·포만감·내구도의 낡고 바랜 `_worn` 채움은 재생성하지 않고 보존했다. 공용 자원 바 틀, 지도 틀, 대화·HUD·메시지·알림 바탕, 공용 행동 버튼 4상태와 키 표시도 유지한다. 공용 행동 버튼은 환전소의 전체 선택/환전 확인 등에 쓰며, 삭제된 구매·판매·수리 확인 버튼을 되살리는 근거로 사용하지 않는다.

사용자 요청으로 v001의 넓은 3열 정보창·목록형 상점·고정 설명창·목록 행·예전 탭/슬롯·시각 스크롤바 11장과 폐기 시안 5장을 삭제했다. v001에는 현재 참조하는 공용 PNG 15장만 남아 있다. [삭제 기록](../cleanup_record.json)의 `deleted_file`은 과거 경로 기록이며 적용 대상이 아니다. 생성 이력에서 삭제된 편집 참조도 `deleted_edit_reference`로 구분하고, 실제 의존 파일인 `edit_reference`에서는 제거했다.

## 적용 작업에 필요한 처리

- 원본 RGBA PNG에는 투명 여백이 있다. `intended_display_size`는 현재 코드의 **논리 표시 크기**이며, 원본 해상도나 생성된 테두리의 정확한 치수가 아니다. [validation.json](validation.json)에 실제 크기와 알파 표본·지문을 기록한다.
- 생성 결과는 지정 비율을 참고한 그림이다. 적용할 때 원본 여백을 정리한 파생본 또는 소스 UV 영역을 사용하고, 최종 표시 크기에 맞춰 조정한다. `sampled_visible_bounds`는 8px 간격·알파 128 기준의 대략적인 그림 영역이며 정확한 재단 좌표나 히트 박스로 확정하지 않는다.
- 일반 패널/툴팁/슬롯의 모서리는 9분할 확대(9-slice)나 목적 크기의 파생본으로 보존할 수 있다. 정보창의 내부 분할은 실제 현재 `Layout`의 340/14/274 구획에 맞춰 보정하며, 그림 테두리에 맞추려고 클릭 좌표를 따로 만들지 않는다. 그리기와 클릭은 기존 공용 레이아웃을 함께 따른다.
- `UiImage`는 현재 원본 전체를 비율 유지로 맞춘다. WIC PNG 로더·캐시는 재사용할 수 있지만 소스 영역·9분할·자원 채움 클리핑이 이미 구현되어 있다고 가정하지 않는다. 적용 작업에서 필요한 렌더링과 실행 폴더 리소스 복사를 처리한다.
- 호버 슬롯의 정상/호버 원본은 생성 도구 특성상 해상도나 여백이 다를 수 있다. 같은 논리 사각형에 정렬한 게임용 파생본을 만들어 전환 시 위치·크기가 바뀌지 않도록 한다.
- 정보창 단독과 서비스 동시 열기의 중앙 정렬, 화면 밖으로 나가지 않는 툴팁, 세부 능력치 덮개와 아래 장비 슬롯 입력 차단, 영역별 휠 페이지/스크롤, 클릭 1회당 거래 1회를 빌드 후 확인한다.
- 소모품 사용·장비 착용/해제·대장간 수리는 이미 아이콘 클릭으로 처리한다. 해당 동작에 새 확인 버튼을 추가하지 않는다. 환전 확인은 유지한다. 인벤토리는 일시정지가 아니며 미궁 지도 M만 기존 규칙대로 정지한다.
- 자산 제작이나 적용 시작 때마다 위 소스 문서와 해시를 다시 확인한다. 기능·좌표가 바뀌면 이미지를 만들기 전에 현재 코드를 우선하고 이 문서·대응표·루트 카탈로그를 갱신한다. C++ 빌드·게임 실행은 사용자가 한다.

## 새로 만든 이미지 17장

| 이름 | 파일 | 현재 논리 크기 |
| --- | --- | --- |
| 정보창 2열 바탕 | [ui_inventory_window.png](panels/ui_inventory_window.png) | 628x550 |
| 캐릭터 영역용 세부 능력치 덮개 | [ui_stats_detail_overlay.png](panels/ui_stats_detail_overlay.png) | 324x398 |
| 오른쪽 5×4 아이콘 상점 바탕 | [ui_shop_window.png](panels/ui_shop_window.png) | 516x550 |
| 오른쪽 아이콘 클릭 수리창 바탕 | [ui_repair_window.png](panels/ui_repair_window.png) | 516x550 |
| 오른쪽 마석 환전창 바탕 | [ui_exchange_window.png](panels/ui_exchange_window.png) | 516x550 |
| 호버 정보 툴팁 바탕 | [ui_hover_tooltip.png](panels/ui_hover_tooltip.png) | 360x(variable 44..384) |
| 44×44 소지품 슬롯 기본 | [ui_bag_slot_normal.png](controls/ui_bag_slot_normal.png) | 44x44 |
| 44×44 소지품 슬롯 호버 | [ui_bag_slot_hover.png](controls/ui_bag_slot_hover.png) | 44x44 |
| 80×64 상점·수리 슬롯 기본 | [ui_shop_slot_normal.png](controls/ui_shop_slot_normal.png) | 80x64 |
| 80×64 상점·수리 슬롯 호버 | [ui_shop_slot_hover.png](controls/ui_shop_slot_hover.png) | 80x64 |
| 52×44 착용 슬롯 기본 | [ui_equipment_slot_normal.png](controls/ui_equipment_slot_normal.png) | 52x44 |
| 52×44 착용 슬롯 호버 | [ui_equipment_slot_hover.png](controls/ui_equipment_slot_hover.png) | 52x44 |
| 구매·판매 모드 비선택 | [ui_trade_tab_inactive.png](controls/ui_trade_tab_inactive.png) | 104x34 |
| 구매·판매 모드 선택 | [ui_trade_tab_active.png](controls/ui_trade_tab_active.png) | 104x34 |
| 능력치 펼침 버튼 기본 | [ui_stat_toggle_normal.png](controls/ui_stat_toggle_normal.png) | 32x30 |
| 능력치 펼침 버튼 호버 | [ui_stat_toggle_hover.png](controls/ui_stat_toggle_hover.png) | 32x30 |
| 공유 Tab 닫기 버튼 바탕 | [ui_close_tab_button.png](controls/ui_close_tab_button.png) | 44x28 |

## 유지한 공용 이미지 15장

| 이름 | 적용 파일 |
| --- | --- |
| NPC 대화창 바탕 | [ui_dialogue_panel](../v001/panels/ui_dialogue_panel.png) |
| 플레이어 HUD 바탕 | [ui_hud_status_panel](../v001/panels/ui_hud_status_panel.png) |
| 시스템 메시지창 바탕 | [ui_message_log_panel](../v001/panels/ui_message_log_panel_clean.png) |
| 지도 테두리 | [ui_map_frame](../v001/panels/ui_map_frame.png) |
| 획득·경고 알림 바탕 | [ui_notification_banner](../v001/panels/ui_notification_banner.png) |
| 공용 버튼 기본 | [ui_button_normal](../v001/controls/ui_button_normal.png) |
| 공용 버튼 마우스 오버 | [ui_button_hover](../v001/controls/ui_button_hover.png) |
| 공용 버튼 누름 | [ui_button_pressed](../v001/controls/ui_button_pressed.png) |
| 공용 버튼 비활성 | [ui_button_disabled](../v001/controls/ui_button_disabled.png) |
| 상호작용 키 표시 바탕 | [ui_interaction_keycap](../v001/controls/ui_interaction_keycap.png) |
| 자원 바 공용 테두리 | [ui_resource_bar_frame](../v001/bars/ui_resource_bar_frame.png) |
| HP 바 채움 | [ui_bar_fill_hp](../v001/bars/ui_bar_fill_hp_worn.png) |
| 기력 바 채움 | [ui_bar_fill_stamina](../v001/bars/ui_bar_fill_stamina_worn.png) |
| 포만감 바 채움 | [ui_bar_fill_satiety](../v001/bars/ui_bar_fill_satiety_worn.png) |
| 내구도 바 채움 | [ui_bar_fill_durability](../v001/bars/ui_bar_fill_durability_worn.png) |

## 검증 범위

새 그림의 2열 구성·좁은 서비스 창·빈 호버 정보 영역·정상/호버 상태를 시각적으로 검토한다. 적용 목록의 파일 존재·중복·RGBA·투명 배경·원본 크기·공용 파일 보존을 검사하고, 제작 기준 소스가 도중에 바뀌지 않았는지 지문을 비교한다. 이 검사는 C++ 실행이나 실제 게임 화면의 배치/가독성 검증을 대신하지 않는다. 정확한 전체 생성/수정 프롬프트는 manifest의 generation 항목에 있다.

선정본 32장은 모두 RGBA PNG이며, 투명 배경과 거의 불투명한 바탕 표본이 있다. 파일 내용 중복은 없고 원본 최대 변은 현재 로더의 4096px 소스 제한 이하다. 최외곽 표본에는 최대 알파 2/255의 거의 투명한 픽셀이 있으며 원본 알파를 보존했다. 공용 이미지 15장의 SHA-256은 v001 기록과 일치한다. 자세한 파일 검사는 validation, 기준 소스 재확인은 [source_verification.json](source_verification.json)에 기록한다.
