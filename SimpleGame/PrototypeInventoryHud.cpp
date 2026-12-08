#include "stdafx.h"
#include "PrototypeWorld.h"
#include "InventoryUiLayout.h"
#include "TownServiceUi.h"
#include "TownEquipment.h"
#include "UiAssets.h"
#include <iomanip>
#include <sstream>

namespace
{
std::wstring StatNumber(float value)
{
    std::wostringstream text;
    text << std::fixed << std::setprecision(std::abs(value - std::round(value)) < .001f ? 0 : 2) << value;
    return text.str();
}

std::wstring WeightText(std::int64_t grams)
{
    return StatNumber(static_cast<float>(grams) / 1000.f);
}

std::wstring StorageText(std::int64_t deciliters)
{
    return StatNumber(static_cast<float>(deciliters) / 10.f);
}

std::wstring ItemLoadText(CarryLoad::Load load)
{
    return L"개당 " + WeightText(load.grams) + L"kg · 수납 " + StorageText(load.deciliters) + L"L";
}

const wchar_t *GearMark(PlayerStatus::EquipmentKind kind)
{
    using PlayerStatus::EquipmentKind;
    switch (kind)
    {
    case EquipmentKind::Axe: return L"도끼";
    case EquipmentKind::Mace: return L"메";
    case EquipmentKind::Hammer: return L"망";
    case EquipmentKind::Shield: return L"방";
    case EquipmentKind::Sword: return L"검";
    case EquipmentKind::Spear: return L"창";
    case EquipmentKind::Bow: return L"활";
    default: return L"";
    }
}
}

void PrototypeWorld::DrawInventoryItem(const InventoryUi::Layout &layout, InventoryUi::Rect cell,
                                       const UiItem &item, bool stock)
{
    const float u = layout.scale, icon = (std::min)(cell.w / 44.f, cell.h / 44.f);
    const bool hovered = m_pointerValid && cell.Contains(layout.LocalX(m_pointerX), layout.LocalY(m_pointerY));
    const Color gold{.94f,.77f,.48f,1}, white{.91f,.9f,.85f,1}, border{.48f,.38f,.28f,1};
    const auto rect = [&](float x, float y, float w, float h, Color color) {
        m_renderer.Rect(layout.X(cell.x + x * icon), layout.Y(cell.y + y * icon), w * icon * u, h * icon * u, color);
    };
    const auto point = [&](float x, float y) {
        return Point{layout.X(cell.x + x * icon), layout.Y(cell.y + y * icon)};
    };
    const auto label = [&](float x, float y, const std::wstring &value, float size, float width) {
        m_renderer.Text(layout.X(cell.x + x), layout.Y(cell.y + y), value, white, size * u, width * u);
    };
    using UiAssets::Asset;
    const bool serviceCell = cell.x >= TownServiceUi::Panel().x;
    const Asset normal = serviceCell ? Asset::ui_shop_slot_normal :
        cell.w == 52 ? Asset::ui_equipment_slot_normal : Asset::ui_bag_slot_normal;
    const Asset hover = serviceCell ? Asset::ui_shop_slot_hover :
        cell.w == 52 ? Asset::ui_equipment_slot_hover : Asset::ui_bag_slot_hover;
    const bool skinned = UiAssets::Draw(m_renderer, hovered ? hover : normal,
        layout.X(cell.x), layout.Y(cell.y), cell.w*u, cell.h*u, u,
        m_pointerLeftDown && hovered ? Color{.85f,.85f,.85f,1} : Color{1,1,1,1});
    const wchar_t *path = InventoryItemImage(item, serviceCell);
    if (skinned && *path && m_renderer.UiImage(path, layout.X(cell.x+4), layout.Y(cell.y+4),
                                              (cell.w-8)*u, (cell.h-8)*u))
    {
        if (item.stoneGrade)
        {
            label(3, 2, std::to_wstring(item.stoneGrade), 10, cell.w-6);
            label(3, cell.h-14, std::to_wstring(m_inventory.Count(item.stoneGrade)), 10, cell.w-6);
        }
        else if (const auto *good = TownGoods::Find(item.good))
        {
            if (!stock)
                label(3, cell.h-14, std::to_wstring(m_inventory.GoodCount(good->id)), 10, cell.w-6);
        }
        else if (const auto *owned = m_playerStats.FindEquipment(item.instance))
        {
            const auto *gear = PlayerStatus::GearDefinition(owned->id);
            if (m_playerStats.IsEquipped(owned->instance))
                label(3, cell.h-17, L"착용", 9, cell.w-6);
            if (gear)
                UiAssets::Bar(m_renderer, Asset::ui_bar_fill_durability,
                    layout.X(cell.x+3), layout.Y(cell.y+cell.h-5), (cell.w-6)*u, 4*u,
                    owned->durability/gear->maxDurability, u*.5f);
            if (owned->durability <= 0)
                UiAssets::Draw(m_renderer, Asset::status_broken_equipment,
                    layout.X(cell.x+cell.w-16), layout.Y(cell.y+2), 14*u, 14*u, u);
        }
        return;
    }
    m_renderer.Rect(layout.X(cell.x), layout.Y(cell.y), cell.w * u, cell.h * u, hovered ? gold : border);
    m_renderer.Rect(layout.X(cell.x + 1), layout.Y(cell.y + 1), (cell.w - 2) * u, (cell.h - 2) * u,
                    hovered ? Color{.23f,.23f,.20f,1} : Color{.07f,.075f,.09f,1});
    if (item.stoneGrade)
    {
        m_renderer.Polygon({point(21,8), point(30,21), point(21,34), point(12,21)}, MagicStoneColor);
        label(3, 2, std::to_wstring(item.stoneGrade), 10, cell.w - 6);
        label(3, cell.h - 14, std::to_wstring(m_inventory.Count(item.stoneGrade)), 10, cell.w - 6);
    }
    else if (const auto *good = TownGoods::Find(item.good))
    {
        const auto count = m_inventory.GoodCount(good->id);
        if (good->satiety > 0)
            rect(10,12,25,18,{.62f,.39f,.19f,1});
        else if (good->use == TownGoods::Use::Heal)
        {
            rect(14,12,16,20,{.65f,.24f,.32f,1});
            rect(18,6,8,8,border);
        }
        else if (good->use == TownGoods::Use::CurePoison || good->use == TownGoods::Use::CureBleed)
            rect(12,12,20,20, good->use == TownGoods::Use::CurePoison ? Color{.28f,.58f,.30f,1}
                                                                                    : Color{.82f,.79f,.68f,1});
        else
            rect(12,12,20,20,{.63f,.52f,.27f,1});
        label(2,1,good->shortName,10,cell.w - 4);
        if (!stock)
            label(3,cell.h - 14,std::to_wstring(count),10,cell.w - 6);
    }
    else if (const auto *gear = PlayerStatus::GearDefinition(item.gear))
    {
        if (gear->kind == PlayerStatus::EquipmentKind::Shield)
            m_renderer.Polygon({point(14,6),point(36,6),point(33,27),point(25,33),point(17,27)}, {.58f,.64f,.68f,1});
        else
        {
            m_renderer.Line(point(18,8),point(35,29),3 * u * icon,border);
            if (gear->kind == PlayerStatus::EquipmentKind::Axe)
                m_renderer.Polygon({point(12,4),point(29,6),point(31,18),point(18,14)}, {.67f,.69f,.72f,1});
            else if (gear->kind == PlayerStatus::EquipmentKind::Mace)
                m_renderer.Ellipse(point(18,8),8 * u * icon,8 * u * icon,{.67f,.69f,.72f,1});
            else if (gear->kind == PlayerStatus::EquipmentKind::Sword || gear->kind == PlayerStatus::EquipmentKind::Spear)
                m_renderer.Polygon({point(10,2),point(12,16),point(23,21),point(20,9)}, {.73f,.77f,.82f,1});
            else
                rect(7,3,23,12,{.67f,.69f,.72f,1});
        }
        label(2,1,GearMark(gear->kind),10,cell.w - 4);
        if (item.instance && m_playerStats.IsEquipped(item.instance))
            label(3,cell.h - 14,L"착용",10,cell.w - 6);
    }
}

void PrototypeWorld::DrawInventoryStatus()
{
    using namespace PlayerStatus;
    using InventoryUi::Layout;
    const Layout layout(m_renderer.Width(), m_renderer.Height(), m_townService != TownService::None || m_exchangeOpen);
    const float u = layout.scale;
    const Color panel{.12f,.13f,.15f,.98f}, dark{.07f,.075f,.09f,1}, border{.48f,.38f,.28f,1};
    const Color white{.91f,.9f,.85f,1}, gold{.94f,.77f,.48f,1}, muted{.66f,.68f,.69f,1}, green{.57f,.83f,.7f,1};
    const auto rect = [&](InventoryUi::Rect r, Color color) {
        m_renderer.Rect(layout.X(r.x),layout.Y(r.y),r.w * u,r.h * u,color);
    };
    const auto frame = [&](InventoryUi::Rect r, Color fill) {
        rect(r,border);
        rect({r.x + 1,r.y + 1,r.w - 2,r.h - 2},fill);
    };
    const auto text = [&](float x, float y, const std::wstring &value, Color color, float size = 15.f,
                          float width = 304.f) {
        m_renderer.Text(layout.X(x),layout.Y(y),value,color,size * u,width * u);
    };
    m_renderer.Rect(0,0,static_cast<float>(m_renderer.Width()),static_cast<float>(m_renderer.Height()),
                    {.015f,.02f,.025f,.55f});
    if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_inventory_window,layout.X(0),layout.Y(0),
                        Layout::Width*u,Layout::Height*u,u))
    {
        frame({0,0,Layout::Width,42},panel);
        frame({0,48,340,502},panel);
        frame({354,48,274,502},panel);
    }
    text(18,10,L"바바리안 · 장비 / 인벤토리 / 상태",gold,19,536);
    const auto close = Layout::Close();
    const bool closeHover = m_pointerValid && close.Contains(layout.LocalX(m_pointerX),layout.LocalY(m_pointerY));
    if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_close_tab_button,layout.X(close.x),layout.Y(close.y),
                        close.w*u,close.h*u,u,closeHover ? (m_pointerLeftDown ? Color{.8f,.8f,.8f,1} : Color{1.15f,1.15f,1.15f,1}) : Color{1,1,1,1}))
        frame(close,dark);
    text(581,16,L"Tab",white,13,32);
    const unsigned nextLevelExperience = PlayerProgression::NextThreshold(m_playerExperience);
    const std::wstring experience = std::to_wstring(m_playerExperience) +
        (nextLevelExperience ? L"/" + std::to_wstring(nextLevelExperience) : L"");
    text(18,64,L"레벨 " + std::to_wstring(PlayerProgression::Level(m_playerExperience)) + L" · 경험치 " + experience,white,17);
    text(18,83,L"탐험가 " + std::to_wstring(m_explorerRank) + L"등급" +
        L" · 명성 " + std::to_wstring(m_worldHistory.Fame()) + L" · 악명 " +
        std::to_wstring(m_worldHistory.Infamy()),white,14);
    text(18,102,StatNumber(m_playerStats.Value(Stat::Height)) + L"cm · " +
        StatNumber(m_playerStats.Value(Stat::BodyWeight)) + L"kg · " +
        L"정수 " + std::to_wstring(AbsorbedEssenceCount()) + L" / " + std::to_wstring(EssenceCapacity()),muted,14);
    text(18,120,L"아이템 레벨 " + StatNumber(m_playerStats.ItemLevel()) + L" / 전투 지수 " +
        StatNumber(m_playerStats.BattleIndex()),gold,14);
    if (m_statusGroup < 0)
    {
        if (!m_renderer.UiImage(L"Assets/UI/barbarian_portrait.png",layout.X(78),layout.Y(150),184 * u,302 * u))
            text(87,295,L"일러스트 파일 없음",muted,13,166);
        constexpr const wchar_t *slots[] = {L"투구",L"갑옷",L"장갑",L"주무기",L"신발",L"보조",
                                            L"목걸이",L"반지 1",L"반지 2",L"장신구",L"장신구",L"장신구"};
        for (int slot = 0; slot < EquipmentSlotCount; ++slot)
        {
            const auto cell = Layout::EquipmentSlot(slot);
            const auto instance = m_playerStats.EquippedInstance(slot);
            if (const auto *owned = m_playerStats.FindEquipment(instance))
                DrawInventoryItem(layout,cell,{TownGoods::Id::Count,owned->id,instance});
            else
            {
                const bool over = m_pointerValid && cell.Contains(layout.LocalX(m_pointerX),layout.LocalY(m_pointerY));
                if (!UiAssets::Draw(m_renderer,over ? UiAssets::Asset::ui_equipment_slot_hover : UiAssets::Asset::ui_equipment_slot_normal,
                                    layout.X(cell.x),layout.Y(cell.y),cell.w*u,cell.h*u,u))
                    frame(cell,dark);
                if (!UiAssets::Draw(m_renderer,UiAssets::EmptySlot(slot),layout.X(cell.x+7),layout.Y(cell.y+4),
                                    (cell.w-14)*u,(cell.h-8)*u,u))
                    text(cell.x + 4,cell.y + 27,slots[slot],muted,10,44);
            }
        }
        for (size_t slot = 0; slot < EssenceCapacity(); ++slot)
        {
            const float y = 447.f - 20.f * static_cast<float>(EssenceCapacity() - slot);
            const auto *essence = m_absorbedEssences[slot];
            frame({80.f,y,180.f,18.f},{.07f,.09f,.12f,.92f});
            text(87,y+1.f,std::wstring(EssenceSlotLabels[slot]) + L"  ·  " +
                 (essence ? essence->name : L"빈 정수 슬롯"),essence ? gold : muted,12,168);
        }
        const auto *weapon = m_playerStats.Equipped(MainHandSlot);
        const auto *shield = m_playerStats.Equipped(OffHandSlot);
        text(18,463,std::wstring(L"오른손: ") + (weapon ? weapon->name : L"없음"),muted,13);
        text(18,482,std::wstring(L"왼손: ") + (shield ? shield->name : L"없음"),muted,13);
        text(18,506,L"공격 " + std::to_wstring(m_playerStats.PhysicalAttack()),white,12);
        text(18,528,L"착용 슬롯 클릭: 장비 해제 · 호버: 정보",muted,11);
    }

    text(374,59,L"상태",gold,18,220);
    for (int group = 0; group < 3; ++group)
    {
        const auto id = static_cast<Group>(group);
        const float y = 86.f + group * 41;
        text(374,y,GroupName(id),white,17,100);
        text(474,y,StatNumber(m_playerStats.Total(id)),gold,17,100);
        const auto toggle = Layout::GroupButton(group);
        const bool over = m_pointerValid && toggle.Contains(layout.LocalX(m_pointerX),layout.LocalY(m_pointerY));
        if (!UiAssets::Draw(m_renderer,over ? UiAssets::Asset::ui_stat_toggle_hover : UiAssets::Asset::ui_stat_toggle_normal,
                            layout.X(toggle.x),layout.Y(toggle.y),toggle.w*u,toggle.h*u,u,
                            m_pointerLeftDown && over ? Color{.85f,.85f,.85f,1} : Color{1,1,1,1}))
            frame(toggle,dark);
        text(588,86.f + group * 41,m_statusGroup == group ? L"-" : L"+",gold,17,22);
    }
    const int hp = m_crystalCave ? m_cavePlayerHp : m_playerStats.MaxHp();
    UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_hp,layout.X(374),layout.Y(196),234*u,16*u,
                  static_cast<float>(hp)/m_playerStats.MaxHp(),u);
    text(374,197,L"HP " + std::to_wstring(hp) + L" / " + std::to_wstring(m_playerStats.MaxHp()),green,12,234);
    const auto &stamina = m_inventory.Stamina();
    const int staminaMaximum = m_playerStats.MaxStamina();
    const auto staminaBar = InfoStaminaBar();
    UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_stamina,layout.X(staminaBar.x),layout.Y(staminaBar.y),
                  staminaBar.w*u,staminaBar.h*u,static_cast<float>(stamina.Ratio(staminaMaximum)),u);
    text(374,216,L"기력 " + std::to_wstring(static_cast<int>(stamina.Current(staminaMaximum))) + L"/" +
        std::to_wstring(staminaMaximum) + (m_crystalCave ? (stamina.CanMove(staminaMaximum) ? L"" : L" · 탈진") : L" · 도시: 정지"),
        stamina.CanMove(staminaMaximum) ? white : gold,12,234);
    UiAssets::Bar(m_renderer,UiAssets::Asset::ui_bar_fill_satiety,layout.X(374),layout.Y(234),234*u,16*u,
                  static_cast<float>(m_inventory.Survival().Satiety()/100.0),u);
    text(374,235,L"포만감 " + std::to_wstring(static_cast<int>(std::ceil(m_inventory.Survival().Satiety()))) +
        L"/100 · " + (m_crystalCave ? L"미궁에서 소모" : L"도시: 정지"),muted,12,234);
    DrawUiStatusIcons(layout.X(InfoStatusX),layout.Y(InfoStatusY),InfoStatusSize*u);
    UiAssets::Draw(m_renderer,UiAssets::Asset::currency_stone_wallet,layout.X(374),layout.Y(289),20*u,20*u,u);
    text(400,292,std::to_wstring(m_inventory.Stones()) + L" 스톤 · 마석 " +
        std::to_wstring(m_inventory.Count()) + L"개",gold,12,208);

    const auto items = InventoryItems();
    const int last = items.empty() ? 0 : static_cast<int>((items.size() - 1) / Layout::PageSize);
    m_inventoryPage = (std::clamp)(m_inventoryPage,0,last);
    for (int slot = 0; slot < Layout::PageSize; ++slot)
    {
        const size_t at = static_cast<size_t>(m_inventoryPage * Layout::PageSize + slot);
        if (at < items.size())
            DrawInventoryItem(layout,Layout::Item(slot),items[at]);
        else
        {
            const auto cell = Layout::Item(slot);
            const bool over = m_pointerValid && cell.Contains(layout.LocalX(m_pointerX),layout.LocalY(m_pointerY));
            if (!UiAssets::Draw(m_renderer,over ? UiAssets::Asset::ui_bag_slot_hover : UiAssets::Asset::ui_bag_slot_normal,
                                layout.X(cell.x),layout.Y(cell.y),cell.w*u,cell.h*u,u))
                frame(cell,dark);
        }
    }
    const auto load = CarryLoad::Current(m_inventory, m_playerStats);
    const auto capacity = CarryLoad::Capacity(m_inventory, m_playerStats);
    text(374,508,L"중량 " + WeightText(load.grams) + L"/" + WeightText(capacity.grams) + L"kg · 수납 " +
         StorageText(load.deciliters) + L"/" + StorageText(capacity.deciliters) + L"L",
         load.grams > capacity.grams || load.deciliters > capacity.deciliters ? gold : white,11,234);
    text(374,530,L"휠: 페이지 " + std::to_wstring(m_inventoryPage + 1) + L" / " + std::to_wstring(last + 1),
         muted,11,234);

    // Expanding stats reuses portrait space; the removed item-list panel never returns.
    if (m_statusGroup >= 0)
    {
        const auto details = Layout::Details();
        if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_stats_detail_overlay,layout.X(details.x),layout.Y(details.y),
                            details.w*u,details.h*u,u))
            frame(details,panel);
        text(18,158,std::wstring(GroupName(static_cast<Group>(m_statusGroup))) + L" · 세부 능력치",gold,17);
        int row = 0, count = 0;
        for (const auto &definition : Definitions)
        {
            if (static_cast<int>(definition.group) != m_statusGroup) continue;
            ++count;
            const int visible = row++ - m_statusScroll;
            if (visible < 0 || visible >= Layout::VisibleRows) continue;
            const auto cell = Layout::DetailRow(visible);
            rect(cell,visible % 2 ? Color{.14f,.15f,.17f,1} : panel);
            text(cell.x + 5,cell.y + 3,definition.name,white,13,190);
            text(cell.x + 200,cell.y + 3,StatNumber(m_playerStats.Value(definition.id)) + definition.unit,gold,13,99);
        }
        text(18,456,L"휠: 스크롤 · 항목 호버: 설명/계수",muted,12);
        text(18,483,std::to_wstring(m_statusScroll + 1) + L"~" +
            std::to_wstring((std::min)(count,m_statusScroll + Layout::VisibleRows)) + L" / " +
            std::to_wstring(count) + L"항목",muted,12);
        text(18,515,L"같은 +/- 버튼으로 닫기 · 능력치 투자 아님",muted,12);
    }
}

void PrototypeWorld::DrawUiTooltip(const std::vector<std::wstring> &lines, const wchar_t *icon)
{
    if (!m_pointerValid || lines.empty())
        return;
    const InventoryUi::Layout layout(m_renderer.Width(),m_renderer.Height());
    const float u = layout.scale;
    std::vector<std::wstring> wrapped;
    // Bound work and texture-cache pressure; no tooltip text rasterization when nothing is hovered.
    for (const auto &line : lines)
    {
        size_t start = 0;
        while (start < line.size() && wrapped.size() < 18)
        {
            size_t end = start, units = 0;
            while (end < line.size() && units + (line[end] < 128 ? 1 : 2) <= 48)
                units += line[end++] < 128 ? 1 : 2;
            wrapped.push_back(line.substr(start,end - start));
            start = end;
        }
    }
    if (wrapped.empty()) return;
    const float width = 360 * u, height = (24 + 20 * wrapped.size()) * u;
    const float x = (std::clamp)(m_pointerX + 16 * u,8 * u,
                                (std::max)(8 * u,m_renderer.Width() - width - 8 * u));
    const float y = (std::clamp)(m_pointerY + 18 * u,8 * u,
                                (std::max)(8 * u,m_renderer.Height() - height - 8 * u));
    if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_hover_tooltip,x,y,width,height,u))
    {
        m_renderer.Rect(x,y,width,height,{.57f,.46f,.30f,1});
        m_renderer.Rect(x + u,y + u,width - 2 * u,height - 2 * u,{.055f,.06f,.075f,.99f});
    }
    if (icon && *icon)
        m_renderer.UiImage(icon,x+12*u,y+8*u,18*u,18*u);
    for (size_t i = 0; i < wrapped.size(); ++i)
        m_renderer.Text(x + (i == 0 && icon ? 36 : 12) * u,y + (10 + 20 * i) * u,wrapped[i],
                        i == 0 ? Color{.95f,.79f,.46f,1} : Color{.88f,.88f,.84f,1},
                        (i == 0 ? 15 : 13) * u,width - (i == 0 && icon ? 48 : 24) * u);
}

void PrototypeWorld::DrawItemTooltip(const UiItem &item, const std::wstring &action)
{
    using namespace PlayerStatus;
    std::vector<std::wstring> lines;
    if (item.stoneGrade)
    {
        StoneAmount minimum = 0, maximum = 0;
        for (const auto &stone : m_inventory.MagicStones())
            if (stone.grade == item.stoneGrade)
            {
                minimum = minimum ? (std::min)(minimum,stone.assessedValue) : stone.assessedValue;
                maximum = (std::max)(maximum,stone.assessedValue);
            }
        lines = {std::to_wstring(item.stoneGrade) + L"등급 마석",
                 L"소지 " + std::to_wstring(m_inventory.Count(item.stoneGrade)) + L"개",
                 ItemLoadText(CarryLoad::MagicStone),
                 L"개별 감정가 " + std::to_wstring(minimum) + L"~" + std::to_wstring(maximum) + L"스톤",
                 L"등급이 같아도 개별 감정가가 다릅니다."};
    }
    else if (const auto *good = TownGoods::Find(item.good))
    {
        lines = {good->name,good->description,
                 L"소지 " + std::to_wstring(m_inventory.GoodCount(good->id)) + L"개",
                 ItemLoadText(CarryLoad::Good(good->id)),
                 L"구매 " + std::to_wstring(good->buyPrice) + L" / 매입 " + std::to_wstring(good->sellPrice) + L"스톤"};
        if (good->id == TownGoods::Id::MagicTorch)
            lines.push_back(std::wstring(L"횃불 ") + (m_inventory.TorchLit() ? L"켬" : L"끔") + L" · 남은 " +
                std::to_wstring(static_cast<int>(std::ceil(m_inventory.TorchFuelMinutes()))) + L"게임 분");
    }
    else if (const auto *gear = GearDefinition(item.gear))
    {
        const auto *owned = m_playerStats.FindEquipment(item.instance);
        lines = {gear->name,
                 std::wstring(L"소재: ") + (gear->material == ShieldDefense::Material::Steel ? L"강철" : L"철"),
                 ItemLoadText(CarryLoad::Gear(item.gear)),
                 L"아이템 레벨 " + StatNumber(gear->itemLevel),
                 L"내구도 " + StatNumber(owned ? owned->durability : gear->maxDurability) + L"/" + StatNumber(gear->maxDurability),
                 gear->kind == EquipmentKind::Shield ? L"방패 타격: 캐릭터 능력치로 결정"
                                                    : L"무기 공격 보정 " + StatNumber(gear->attack),
                 L"구매가 " + std::to_wstring(TownEquipment::BasePrice(item.gear)) + L"스톤"};
        if (owned)
        {
            lines.push_back(L"개체 #" + std::to_wstring(owned->instance) +
                (m_playerStats.IsEquipped(owned->instance) ? L" · 착용 중" : L""));
            lines.push_back(L"매입가 " + std::to_wstring(TownEquipment::SellPrice(*owned).value_or(0)) + L"스톤");
        }
        if (gear->kind == EquipmentKind::Shield)
            lines.push_back(L"단독 또는 메이스·망치와 함께 착용");
    }
    if (!action.empty()) lines.push_back(action);
    const bool stock = m_townService == TownService::Shop &&
        InventoryUi::Layout(m_renderer.Width(),m_renderer.Height(),true).LocalX(m_pointerX) >= TownServiceUi::Panel().x;
    DrawUiTooltip(lines,InventoryItemImage(item,stock));
}

void PrototypeWorld::DrawInventoryTooltip()
{
    using namespace PlayerStatus;
    using InventoryUi::Layout;
    if (!m_pointerValid) return;
    const Layout layout(m_renderer.Width(),m_renderer.Height(),m_townService != TownService::None || m_exchangeOpen);
    const float x = layout.LocalX(m_pointerX), y = layout.LocalY(m_pointerY);
    if (DrawUiStatusTooltip(layout.X(InfoStatusX),layout.Y(InfoStatusY),InfoStatusSize*layout.scale))
        return;
    if (InfoStaminaBar().Contains(x,y))
    {
        DrawStaminaTooltip();
        return;
    }
    if (m_statusGroup >= 0 && Layout::Details().Contains(x,y))
    {
        int row = 0;
        for (const auto &definition : Definitions)
        {
            if (static_cast<int>(definition.group) != m_statusGroup) continue;
            const int visible = row++ - m_statusScroll;
            if (visible < 0 || visible >= Layout::VisibleRows || !Layout::DetailRow(visible).Contains(x,y)) continue;
            const auto part = [&](Source source) { return StatNumber(m_playerStats.Contribution(definition.id,source)); };
            DrawUiTooltip({definition.name,definition.description,
                L"현재 " + StatNumber(m_playerStats.Value(definition.id)) + definition.unit +
                (definition.weight == 0 ? L" · 점수 제외" : L" · 계수 " + StatNumber(definition.weight)),
                L"기초 " + part(Source::Base) + L" / 정수 " + part(Source::Essence) + L" / 장비 " + part(Source::Equipment),
                L"영구 " + part(Source::Permanent) + L" / 일시 " + part(Source::Temporary) +
                L" / 보정 전 " + StatNumber(m_playerStats.Raw(definition.id)),
                std::wstring(L"분류: ") + (definition.referencedGroup ? L"참고자료 근거" : L"자체 설계") +
                L" / 계수: " + (definition.referencedWeight ? L"참고자료 근거" : L"자체 설계")});
            return;
        }
        return; // Portrait/equipment underneath the open details is not interactive.
    }
    if (m_statusGroup < 0)
        for (int slot = 0; slot < EquipmentSlotCount; ++slot)
            if (Layout::EquipmentSlot(slot).Contains(x,y))
            {
                if (const auto *owned = m_playerStats.FindEquipment(m_playerStats.EquippedInstance(slot)))
                    DrawItemTooltip({TownGoods::Id::Count,owned->id,owned->instance},
                                    m_exchangeOpen ? L"환전 중에는 장비를 변경할 수 없습니다." : L"클릭: 착용 해제");
                return;
            }
    const auto items = InventoryItems();
    for (int slot = 0; slot < Layout::PageSize; ++slot)
    {
        const size_t at = static_cast<size_t>(m_inventoryPage * Layout::PageSize + slot);
        if (at >= items.size()) break;
        if (!Layout::Item(slot).Contains(x,y)) continue;
        const auto &item = items[at];
        DrawItemTooltip(item,item.stoneGrade ? (m_exchangeOpen ? L"클릭: 이 등급 환전 선택" : L"마석은 환전소에서 환전합니다.")
            : m_exchangeOpen ? L"환전 중에는 물품을 사용할 수 없습니다."
            : item.instance ? L"클릭: 장비 착용" : L"클릭: 물품 사용 / 도구 확인");
        return;
    }
    if (m_townService == TownService::Shop)
    {
        const auto offers = TownServiceOffers();
        for (int i = 0; i < TownServiceUi::PageSize; ++i)
        {
            const size_t at = static_cast<size_t>(m_servicePage * TownServiceUi::PageSize + i);
            if (at >= offers.size()) break;
            if (TownServiceUi::Item(i).Contains(x,y))
            {
                DrawItemTooltip(offers[at],m_serviceSelling ? L"클릭: 1개 판매 (착용 중이면 해제)" : L"클릭: 1개 구매");
                return;
            }
        }
    }
    else if (m_townService == TownService::Repair)
        for (int i = 0; i < 2; ++i)
        {
            if (!TownServiceUi::Item(i).Contains(x,y)) continue;
            const int slot = i == 0 ? MainHandSlot : OffHandSlot;
            const auto *owned = m_playerStats.FindEquipment(m_playerStats.EquippedInstance(slot));
            if (!owned) return;
            const auto *gear = GearDefinition(owned->id);
            if (!gear) return;
            const auto quote = TownGoods::RepairPrice(TownEquipment::BasePrice(owned->id),owned->durability,gear->maxDurability);
            DrawItemTooltip({TownGoods::Id::Count,owned->id,owned->instance},
                quote ? L"클릭: 완전 수리 · " + std::to_wstring(*quote) + L"스톤" : L"수리할 수 없는 장비입니다.");
            return;
        }
}
const wchar_t *PrototypeWorld::InventoryItemImage(const UiItem &item, bool stock) const
{
    if (item.gear == PlayerStatus::GearId::Bow) return L"Assets/Combat/v001/gear_hunting_bow.png";
    using UiAssets::Asset;
    const Asset asset = item.stoneGrade ? Asset::currency_magic_stone :
        item.gear != PlayerStatus::GearId::Count ? UiAssets::GearIcon(item.gear) :
        UiAssets::GoodIcon(item.good,!stock && m_inventory.TorchLit());
    return UiAssets::Get(asset).path;
}

void PrototypeWorld::DrawStaminaTooltip()
{
    const auto &stamina = m_inventory.Stamina();
    const int maximum = m_playerStats.MaxStamina();
    const float endurance = m_playerStats.Value(PlayerStatus::Stat::Endurance);
    const float recovery = static_cast<float>(PlayerStamina::RecoveryPerMinute(endurance));
    DrawUiTooltip({L"기력 · 미궁 전용",
        L"현재 " + StatNumber(static_cast<float>(stamina.Current(maximum))) + L" / " + std::to_wstring(maximum) +
            L" (" + StatNumber(static_cast<float>(stamina.Ratio(maximum)*100)) + L"%)",
        m_crystalCave ? (stamina.Sleeping() ? L"수면 중: 직접 기상 불가 · 2시간 후 자동 기상" :
            stamina.CanMove(maximum) ? L"이동 가능 · 10% 미만이면 이동 불가" : L"탈진: 10% 미만 · B로 수면 회복") : L"도시에서는 소모·회복·이동 제한 없음",
        L"최대 기력: 지구력 ×10 (임시 공식)",
        L"게임시간당 걷기 " + StatNumber(static_cast<float>(PlayerStamina::WalkCostPerMinute*60)) +
            L" / 달리기 " + StatNumber(static_cast<float>(PlayerStamina::RunCostPerMinute*60)) + L" 소모 (재생 별도)",
        L"초기 스탯: 걷기 24시간 / 달리기 12시간에 10%",
        L"공격 시작 1회당 " + StatNumber(static_cast<float>(PlayerStamina::AttackCost)) + L" 소모 · 방패 타격 포함",
        L"기본 재생 " + StatNumber(recovery) + L"/게임분 · 지구력 비례",
        L"B 수면 시작 · 2시간 후 자동 기상 · 자동 휴식 재생 없음",
        L"수면 1게임시간당 " + StatNumber(static_cast<float>(PlayerStamina::SleepRecoveryPerMinute(endurance)*60)) + L" 회복",
        L"수면 중에도 몬스터에게 공격받아 사망할 수 있음",
        L"식량·포션·도시 왕복은 기력을 충전하지 않음",
        L"소모·회복 계수는 게임용 임시 밸런스"});
}

std::vector<PrototypeWorld::UiStatusIcon> PrototypeWorld::UiStatusIcons() const
{
    using UiAssets::Asset;
    std::vector<UiStatusIcon> icons;
    const auto &ailments = m_inventory.Ailments();
    if (ailments.bleeding > 0)
        icons.push_back({UiAssets::Get(Asset::status_bleeding).path,
            std::to_wstring(static_cast<int>(std::ceil(ailments.bleeding))),
            {L"출혈", L"남은 시간 " + std::to_wstring(static_cast<int>(std::ceil(ailments.bleeding))) + L"초",
             L"2초마다 최대 HP 1% 손실 (올림, 최소 1)", L"붕대를 사용하면 출혈 해제", L"피해와 남은 시간 감소는 미궁에서만 적용"}});
    if (ailments.poison > 0)
    {
        const bool skeleton = HasEssence(Essence::Kind::Skeleton);
        const bool sandman = HasEssence(Essence::Kind::Sandman);
        const std::wstring movement = ailments.poisonMovement > 0
            ? L"이동속도 50% 감소" + (sandman ? L" · 남은 시간 " +
                std::to_wstring(static_cast<int>(std::ceil(ailments.poisonMovement))) + L"초" : L"")
            : L"이동 둔화 해제";
        icons.push_back({UiAssets::Get(Asset::status_paralytic_poison).path,
            std::to_wstring(static_cast<int>(std::ceil(ailments.poison))),
            {L"마비독", L"남은 시간 " + std::to_wstring(static_cast<int>(std::ceil(ailments.poison))) + L"초",
             movement, skeleton ? L"공격속도 35% 감소 · 메마른 뼈" : L"공격속도 50% 감소",
             L"약초를 사용하면 마비독 해제"}});
    }
    if (m_inventory.Survival().Satiety() <= 30)
    {
        const auto &survival = m_inventory.Survival();
        const int reduction = static_cast<int>(std::lround((1.f-survival.MovementScale())*100.f));
        icons.push_back({UiAssets::Get(Asset::status_hunger).path,L"!",
            {survival.Satiety() <= 0 ? L"기아" : L"허기",
             L"포만감 " + StatNumber(static_cast<float>(survival.Satiety())) + L"/100 · 이동속도 " + std::to_wstring(reduction) + L"% 감소",
             L"포만감 30 → 0: 감속 10% → 80% 선형 증가",
             L"포만감 0: 게임 시간 1분마다 최대 HP 1% 손실",
             L"돌빵·육포로 포만감 회복 · 페널티는 미궁에서만 적용"}});
    }
    bool broken = false;
    for (int slot : {PlayerStatus::MainHandSlot,PlayerStatus::OffHandSlot})
        broken |= m_playerStats.Equipped(slot) && m_playerStats.Durability(slot) <= 0;
    if (broken)
        icons.push_back({UiAssets::Get(Asset::status_broken_equipment).path,L"0",
                        {L"내구도 0 장비", L"무기 공격 보정·방패 방어 기능 상실",
                         L"장비는 파괴되지 않습니다. 대장간에서 수리하세요."}});
    return icons;
}

InventoryUi::Rect PrototypeWorld::UiStatusBounds(float x, float y, float size, size_t index)
{
    return {x + static_cast<float>(index)*size*1.25f, y, size, size};
}

void PrototypeWorld::DrawUiStatusIcons(float x, float y, float size)
{
    const auto icons = UiStatusIcons();
    for (size_t i = 0; i < icons.size(); ++i)
    {
        const auto rect = UiStatusBounds(x,y,size,i);
        m_renderer.UiImage(icons[i].path,rect.x,rect.y,rect.w,rect.h);
        m_renderer.Text(rect.x+size*.1f,rect.y+size*.55f,icons[i].label,{1,.91f,.75f,1},size*.4f,size*.9f);
    }
}

bool PrototypeWorld::DrawUiStatusTooltip(float x, float y, float size)
{
    if (!m_pointerValid) return false;
    const auto icons = UiStatusIcons();
    for (size_t i = 0; i < icons.size(); ++i)
        if (UiStatusBounds(x,y,size,i).Contains(static_cast<float>(m_pointerX),static_cast<float>(m_pointerY)))
        {
            DrawUiTooltip(icons[i].description,icons[i].path);
            return true;
        }
    return false;
}
