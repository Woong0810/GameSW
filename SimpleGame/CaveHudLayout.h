#pragma once
namespace CaveHud
{
// Resource rows stay inside the skin's decorative inset, below the location header.
inline constexpr float PanelY = 96, PanelHeight = 232;
inline constexpr float HpY = 116, StaminaY = 140, SatietyY = 164, SoulY = 188, ShieldY = 212;
inline constexpr float StatusY = 240, TorchY = 282, LootY = 334, SleepY = 362;
}

namespace InteractionHud
{
inline constexpr float LogX = 20, LogBottom = 16, LogHeight = 110;
inline constexpr float DialogueX = 24, DialogueBottom = 174, DialogueHeight = 164;
inline constexpr float DialogueInset = 66, ChoiceTop = 114, ChoiceHeight = 28;
inline constexpr float ChoiceWidth = 228, ChoiceGap = 12;
}
