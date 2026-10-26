// Optional standalone regression source; not compiled/run by the assistant.
#include "../SimpleGame/PlayerInventory.h"
#include <cassert>
#include <cmath>

int main()
{
    using namespace PlayerAilments;
    const Resistance base{};
    assert(Chance(Kind::Bleeding, base) == .5f && Chance(Kind::ParalyticPoison, base) == .5f);
    assert(Chance(Kind::Bleeding, {11,0,0}) < .5f);
    assert(Chance(Kind::ParalyticPoison, {1,0,10}) < .5f);
    State state;
    assert(!state.Inflict(Kind::Bleeding, base, .5f));
    assert(state.Inflict(Kind::Bleeding, base, .1f));
    assert(state.Inflict(Kind::ParalyticPoison, base, .1f));
    int hp = 100;
    state.Advance(1, true, hp, 100);
    state.Inflict(Kind::Bleeding, base, .1f);
    state.Advance(1, true, hp, 100);
    assert(hp == 99); // Reapplication does not reset the tick or multiply damage.
    assert(state.Cure(Kind::ParalyticPoison) && state.Active(Kind::Bleeding));
    assert(state.Cure(Kind::Bleeding) && !state.Cure(Kind::Bleeding));
    for (int fps : {20,30,60,120})
    {
        State s; int life = 100;
        s.Inflict(Kind::Bleeding, base, .1f);
        for (int i=0; i<20*fps; ++i) s.Advance(1.0/fps,true,life,100);
        assert(life == 90);
    }
    PlayerInventory bag;
    bag.ResetPrototype();
    assert(bag.BuyGood(TownGoods::Id::Herb) == TradeStatus::Ready);
    assert(bag.BuyGood(TownGoods::Id::Bandage) == TradeStatus::Ready);
    assert(!bag.CureGood(TownGoods::Id::Herb) && bag.GoodCount(TownGoods::Id::Herb)==1);
    bag.InflictAilment(Kind::Bleeding,base,.1f);
    bag.InflictAilment(Kind::ParalyticPoison,base,.1f);
    assert(bag.CureGood(TownGoods::Id::Herb) && bag.Ailments().Active(Kind::Bleeding));
    assert(!bag.UseGood(TownGoods::Id::Bandage,hp,100));
    assert(bag.CureGood(TownGoods::Id::Bandage) && hp==99);
    assert(!bag.Ailments().Active(Kind::Bleeding));
}
