// DBC client data files (WDBC) as loaded by the server's DBC stores: the first input byte
// selects one of the real record formats from src/server/shared/DataStores/DBCfmt.h, the rest
// is the .dbc file. Mirrors DBCStorageBase::Load (src/server/shared/DataStores/DBCStore.cpp):
// DBCFileLoader::Load -> AutoProduceData -> AutoProduceStrings.
#include "DBCFileLoader.h"
#include "DBCfmt.h"
#include "scratch.h"
#include <iterator>

static char const* const kFormats[] = {
    Achievementfmt, AchievementCategoryfmt, AchievementCriteriafmt, AreaTableEntryfmt, AreaGroupEntryfmt,
    AreaPOIEntryfmt, AuctionHouseEntryfmt, BankBagSlotPricesEntryfmt, BarberShopStyleEntryfmt,
    BattlemasterListEntryfmt, CharStartOutfitEntryfmt, CharSectionsEntryfmt, CharTitlesEntryfmt,
    ChatChannelsEntryfmt, ChrClassesEntryfmt, ChrRacesEntryfmt, CinematicCameraEntryfmt,
    CinematicSequencesEntryfmt, CreatureDisplayInfofmt, CreatureDisplayInfoExtrafmt, CreatureFamilyfmt,
    CreatureModelDatafmt, CreatureSpellDatafmt, CreatureTypefmt, CurrencyTypesfmt, DestructibleModelDatafmt,
    DungeonEncounterfmt, DurabilityCostsfmt, DurabilityQualityfmt, EmotesEntryfmt, EmotesTextEntryfmt,
    EmotesTextSoundEntryfmt, FactionEntryfmt, FactionTemplateEntryfmt, GameObjectArtKitfmt,
    GameObjectDisplayInfofmt, GemPropertiesEntryfmt, GlyphPropertiesfmt, GlyphSlotfmt, GtDatabasefmt,
    Holidaysfmt, Itemfmt, ItemBagFamilyfmt, ItemDisplayTemplateEntryfmt, ItemExtendedCostEntryfmt,
    ItemLimitCategoryEntryfmt, ItemRandomPropertiesfmt, ItemRandomSuffixfmt, ItemSetEntryfmt,
    LFGDungeonEntryfmt, LightEntryfmt, LiquidTypefmt, LockEntryfmt, MailTemplateEntryfmt, MapEntryfmt,
    MapDifficultyEntryfmt, MovieEntryfmt, NamesReservedfmt, NamesProfanityfmt, OverrideSpellDatafmt,
    PowerDisplayfmt, QuestSortEntryfmt, QuestXPfmt, QuestFactionRewardfmt, PvPDifficultyfmt,
    RandomPropertiesPointsfmt, ScalingStatDistributionfmt, ScalingStatValuesfmt, SkillLinefmt,
    SkillLineAbilityfmt, SkillRaceClassInfofmt, SkillTiersfmt, SoundEntriesfmt, SpellCastTimefmt,
    SpellCategoryfmt, SpellDifficultyfmt, SpellDurationfmt, SpellEntryfmt, SpellFocusObjectfmt,
    SpellItemEnchantmentfmt, SpellItemEnchantmentConditionfmt, SpellRadiusfmt, SpellRangefmt,
    SpellRuneCostfmt, SpellShapeshiftFormEntryfmt, SpellVisualfmt, StableSlotPricesfmt, SummonPropertiesfmt,
    TalentEntryfmt, TalentTabEntryfmt, TaxiNodesEntryfmt, TaxiPathEntryfmt, TaxiPathNodeEntryfmt,
    TeamContributionPointsfmt, TotemCategoryEntryfmt, TransportAnimationfmt, TransportRotationfmt,
    VehicleEntryfmt, VehicleSeatEntryfmt, WMOAreaTableEntryfmt, WorldMapAreaEntryfmt, WorldMapOverlayEntryfmt,
};

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
    if (size < 1)
        return -1;
    char const* fmt = kFormats[data[0] % std::size(kFormats)];
    std::string path = MayhemScratchDir() + "input.dbc";
    if (!MayhemWriteFile(path, data + 1, size - 1))
        return 0;

    DBCFileLoader dbc;
    if (!dbc.Load(path.c_str(), fmt))
        return 0;

    uint32 indexTableSize = 0;
    char** indexTable = nullptr;
    char* dataTable = dbc.AutoProduceData(fmt, indexTableSize, indexTable);
    char* strings = dbc.AutoProduceStrings(fmt, dataTable);
    delete[] strings;
    delete[] dataTable;
    delete[] reinterpret_cast<char*>(indexTable);
    return 0;
}
