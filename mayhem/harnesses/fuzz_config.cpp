// Server configuration files (worldserver.conf / authserver.conf), as the apps load them at
// startup: ConfigMgr::Configure + LoadAppConfigs (line parser, sections, quoting, duplicate
// keys), then typed GetOption<T> lookups (Acore::StringTo conversions). Each input replaces the
// whole option table (LoadInitial clears it). Only non-critical options are queried: a missing
// critical option (RealmID, *DatabaseInfo) is a deliberate startup abort, not a bug.
#include "Config.h"
#include "Define.h"
#include "scratch.h"

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
    std::string path = MayhemScratchDir() + "worldserver.conf";
    if (!MayhemWriteFile(path, data, size))
        return 0;

    sConfigMgr->Configure(path, {});
    if (!sConfigMgr->LoadAppConfigs())
        return 0;

    (void)sConfigMgr->GetOption<int32>("WorldServerPort", 8085, false);
    (void)sConfigMgr->GetOption<uint32>("PlayerLimit", 1000, false);
    (void)sConfigMgr->GetOption<std::string>("DataDir", ".", false);
    (void)sConfigMgr->GetOption<float>("Rate.Health", 1.0f, false);
    (void)sConfigMgr->GetOption<bool>("AllowTwoSide.Interaction.Chat", false, false);
    (void)sConfigMgr->GetOption<uint64>("MaxCoreStuckTime", 0, false);
    (void)sConfigMgr->GetKeysByString("Logger.");
    return 0;
}
