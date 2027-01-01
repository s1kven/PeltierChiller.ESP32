// Replaces the services that need a real SD card, a network or timers. The headers in src/ are
// used unchanged, only the implementation is different. Files are kept in SimulatedBoard, and
// the other services do nothing.

#include <SimulatedBoard.h>
#include "Services/FileService.h"
#include "Services/LogService.h"
#include "Services/TimeService.h"
#include "Services/WifiService.h"

// A file with one byte is unfinished, like in the real service.
static bool markFile(const char* path)
{
	return board.files[path].length() <= 1 || board.changeFile(path, "{");
}

bool Services::FileService::readFile(const char* path, String& content)
{
	std::string file = board.files.count(path) ? board.files[path] : "";
	bool isRead = !board.isCardUnreadable || file.empty();
	content = (isRead ? file : file.substr(0, file.length() / 2)).c_str();
	return isRead && file.length() != 1;
}

// The real service also reads the content back. SimulatedBoard has only the result: a failed step.
bool Services::FileService::writeFile(const char* fileName, const String& content)
{
	return markFile(fileName) && !board.isCardFull && !board.isCardUnreadable
		&& board.changeFile(fileName, content.c_str());
}

bool Services::FileService::clearFile(const char* fileName)
{
	return markFile(fileName);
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
