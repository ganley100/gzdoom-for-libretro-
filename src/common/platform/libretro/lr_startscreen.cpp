// Startup screen for the libretro core: progress goes to the frontend log.
#include "st_start.h"

class FLibretroStartupScreen : public FStartupScreen
{
public:
	FLibretroStartupScreen(int max_progress) : FStartupScreen(max_progress) {}
};

FStartupScreen *FStartupScreen::CreateInstance(int max_progress)
{
	return new FLibretroStartupScreen(max_progress);
}
