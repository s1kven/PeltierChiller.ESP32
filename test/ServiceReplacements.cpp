// Replaces the services that need a real SD card, a network or timers. The headers in src/ are
// used unchanged, only the implementation is different. Files are kept in SimulatedBoard, and
// the other services do nothing.

#include <SimulatedBoard.h>
#include "Services/FileService.h"
#include "Services/LogService.h"
#include "Services/TimeService.h"
#include "Services/WifiService.h"

String Services::FileService::readFile(const char* path)
{
	return String(board.files[path].c_str());
}

// Returns the number of written bytes. The real service also writes a line break of 2 bytes.
uint32_t Services::FileService::writeFile(const char* fileName, String content)
{
	if (board.isCardFull)
	{
		return 0;
	}
	board.files[fileName] = std::string(content.c_str()) + "\r\n";
	return board.files[fileName].length();
}

Services::LogService::LogService(Communication::Models::Configurations::LogConfiguration* logConfig,
	uint32_t logFileInitDelay)
{
	_isEnabled = logConfig->getIsEnabled();
}

Services::LogService::~LogService()
{
}

void Services::LogService::addToLogQueue(String content)
{
}

void Services::LogService::pushContentToLog()
{
}

bool Services::LogService::getIsEnabled()
{
	return _isEnabled;
}

Services::TimeService::TimeService(String ntpServer)
{
}

Services::TimeService::~TimeService()
{
}

Services::WifiService::WifiService(Communication::Models::Configurations::WifiConfiguration* wifiConfig)
{
}

Services::WifiService::~WifiService()
{
}
