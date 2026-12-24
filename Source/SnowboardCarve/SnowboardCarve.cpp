#include "LaunchPicture.h"
#include "Modules/ModuleManager.h"

class FSnowboardCarveModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		LaunchPicture::NameWindow();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FSnowboardCarveModule, SnowboardCarve, "SnowboardCarve");
