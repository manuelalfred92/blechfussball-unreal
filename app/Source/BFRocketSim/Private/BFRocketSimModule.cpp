#include "Modules/ModuleManager.h"
#include "BFRocketSim.h"

class FBFRocketSimModule : public IModuleInterface
{
public:
	virtual void StartupModule() override {}
	virtual void ShutdownModule() override { BFRS::ResetAll(); }
};

IMPLEMENT_MODULE(FBFRocketSimModule, BFRocketSim);
