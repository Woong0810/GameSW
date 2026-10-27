# 현재 UI가 사용하는 공용 이미지 v001

2026-10-27. 이 폴더에는 **현재 UI v002가 사용하는 공용 이미지 15장만** 남아 있다. 정보창·상점·수리·환전·호버 UI 전체 적용 기준은 [v002 README](../v002/README.md)와 [v002 manifest](../v002/manifest.json)다. 아이템 아이콘의 `../../v001/`은 별도 팩이므로 이 폴더와 혼동하지 않는다.

사용자 요청으로 이전 배치용 UI 11장과 폐기 시안 5장을 삭제했다. 오래된 3열 정보창·목록형 상점의 적용 안내와 manifest 항목도 제거했다. 이 폴더의 [manifest.json](manifest.json)은 아래 공용 이미지 15장만 정의한다. 삭제 파일과 이유는 [cleanup_record.json](../cleanup_record.json)에 기록하며, 과거 원본은 Git 이력에서 복구할 수 있다.

## 유지한 공용 이미지

| 용도 | 안정 ID | 현재 파일 |
| --- | --- | --- |
| NPC 대화창 | `ui_dialogue_panel` | [대화창](panels/ui_dialogue_panel.png) |
| 플레이어 HUD | `ui_hud_status_panel` | [HUD](panels/ui_hud_status_panel.png) |
| 시스템 메시지창 | `ui_message_log_panel` | [메시지창](panels/ui_message_log_panel_clean.png) |
| 지도 테두리 | `ui_map_frame` | [지도 틀](panels/ui_map_frame.png) |
| 획득·경고 알림 | `ui_notification_banner` | [알림](panels/ui_notification_banner.png) |
| 공용 버튼 기본 | `ui_button_normal` | [기본](controls/ui_button_normal.png) |
| 공용 버튼 호버 | `ui_button_hover` | [호버](controls/ui_button_hover.png) |
| 공용 버튼 누름 | `ui_button_pressed` | [누름](controls/ui_button_pressed.png) |
| 공용 버튼 비활성 | `ui_button_disabled` | [비활성](controls/ui_button_disabled.png) |
| 상호작용 키 바탕 | `ui_interaction_keycap` | [키 바탕](controls/ui_interaction_keycap.png) |
| 자원 바 테두리 | `ui_resource_bar_frame` | [바 틀](bars/ui_resource_bar_frame.png) |
| HP 채움 | `ui_bar_fill_hp` | [낡은 HP 바](bars/ui_bar_fill_hp_worn.png) |
| 기력 채움 | `ui_bar_fill_stamina` | [낡은 기력 바](bars/ui_bar_fill_stamina_worn.png) |
| 포만감 채움 | `ui_bar_fill_satiety` | [낡은 포만감 바](bars/ui_bar_fill_satiety_worn.png) |
| 내구도 채움 | `ui_bar_fill_durability` | [낡은 내구도 바](bars/ui_bar_fill_durability_worn.png) |

## 적용과 검증

원작과 스토리 배경의 미궁 생존·라프도니아 분위기를 기준으로 낡은 철·절제된 황동·어두운 읽기 영역을 제작했다. 원작의 공식 UI 복원본이 아니다. 자원 채움은 사용자가 요청한 빛이 바랜 무광 `_worn` 파일을 유지했다. 공용 버튼은 환전소 등의 현재 기능에서 쓰며 삭제된 거래·수리 확인 기능을 추가하는 근거로 삼지 않는다.

안정 ID가 아닌 manifest의 실제 `file` 경로로 로드한다. 원본의 투명 여백을 정리한 게임용 파생본이나 소스 UV 보정이 필요하며, `intended_display_size`와 알파 표본 영역을 정확한 재단·클릭 좌표로 취급하지 않는다. 자원 바는 빈 트랙 → 비율에 맞춰 자른 채움 → 투명 테두리 → 게임 글자 순서로 그린다. 구체적인 현재 배치와 로더 관련 처리 사항은 v002 안내를 따른다.

[validation.json](validation.json)은 남아 있는 15장의 원본 크기·알파 표본·SHA-256을 기록한다. [bar_revision_validation.json](bar_revision_validation.json)의 이전 색상 비교는 삭제 전 측정 이력이다. 해당 `deleted_file`은 현재 파일이 아니며 다시 측정할 입력으로 사용하지 않는다. 생성 프롬프트는 manifest에 보존하고, 삭제된 편집 입력은 `deleted_edit_reference`로 구분한다.

이 폴더는 [공용 자산 폴더 안내](../../README.md)에 따라 계속 업데이트된다. 게임 코드·빌드·게임 실행은 이번 정리 작업에서 수행하지 않았다.
