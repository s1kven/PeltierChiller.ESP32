#include "FileService.h"

bool Services::FileService::createDirectory(const char *directory)
{
	loadVolume();
	if (_sd.exists(directory) || (!_sd.exists(directory) && _sd.mkdir(directory))) 
	{
		return true;
	}
	return false;
}

LinkedList<Helpers::FileInfo>* Services::FileService::getFilesOlderThanDate(String directory, struct tm selectedDate)
{
	LinkedList<Helpers::FileInfo>* files = new LinkedList<Helpers::FileInfo>();

	FsFile fatDirectory = _sd.open(directory);
	if (!fatDirectory)
	{
		return files;
	}

	SdFile file;
	while (file.openNext(&fatDirectory, O_RDONLY)) 
	{
		if (!file.isHidden() && file.isFile()) 
		{
			uint16_t date, time;
			if(file.getCreateDateTime(&date, &time))
			{
				struct tm creationDate;
				_timeService->convertToTmStruct(date, time, creationDate);
				time_t selectedDateTime = mktime(&selectedDate);
				time_t creationDateTime = mktime(&creationDate);
				double timeDifference = difftime(creationDateTime, selectedDateTime);
				if(timeDifference < 0)
				{
					Helpers::FileInfo info;
					char nameBuffer[100];
					file.getName(nameBuffer, sizeof(nameBuffer));
					info.name = "/" + String(nameBuffer);
					info.size = file.fileSize();
					info.creationTime = creationDate;
					files->add(info);
				}
			}
		}
		file.close();
	  }

	return files;
}

bool Services::FileService::init(uint8_t cs)
{
	_isCardInit = _sd.begin(cs, SD_SCK_MHZ(16));
	_isVolumeLoaded = _isCardInit;
	return _isCardInit;
}

bool Services::FileService::loadVolume()
{
	if (_isCardInit && !_isVolumeLoaded)
	{
		// Ends a failed read. Without it, SdFat cannot read the same sector again.
		_sd.card()->syncDevice();
		_isVolumeLoaded = _sd.volumeBegin();
	}
	return _isVolumeLoaded;
}

// Call it after every error, because SdFat keeps a sector that it could not write, and does not read
// anything until it is written. If the card does not answer now, the next access tries it again.
bool Services::FileService::reloadVolume()
{
	_isVolumeLoaded = false;
	return loadVolume();
}

bool Services::FileService::readFile(const char* path, String& content)
{
	content = "";
	loadVolume();
	SdFile file;
	if (!file.open(path, O_READ))
	{
		return reloadVolume() && !_sd.exists(path);
	}
	uint32_t size = file.fileSize();
	while (content.length() < size)
	{
		int character = file.read();
		if (character < 0)
		{
			break;
		}
		content += (char)character;
	}
	file.close();
	if (content.length() != size)
	{
		reloadVolume();
		return false;
	}
	return size != _unfinishedFileSize;
}

uint32_t Services::FileService::appendFile(const char *fileName, String content)
{
	uint32_t bytesWrite = 0;
	SdFile file;
	if (file.open(fileName, O_RDWR | O_AT_END))
	{
		bytesWrite = file.println(content);
		file.close();
	}
	return bytesWrite;
}

uint32_t Services::FileService::appendFile(const char *path, const char *fileName, String content)
{
	if(createDirectory(path) && _sd.open(path, O_DIRECTORY))
	{
		return appendFile((String(path) + String(fileName)).c_str(), content);
	}
	return 0;
}

uint32_t Services::FileService::appendFile(const char *path, const char *fileName, std::queue<String> &content)
{
	if(createDirectory(path) && _sd.open(path, O_DIRECTORY))
	{
		uint32_t bytesWrite = 0;
		SdFile file;
		if (file.open((String(path) + String(fileName)).c_str(), O_RDWR | O_AT_END))
		{
			bytesWrite = 0;
			while(!content.empty())
			{
				bytesWrite += file.println(content.front());
				content.pop();
			}
			file.close();
		}
		return bytesWrite;
	}
	return 0;
}

// The card gets the full length of the file only in close(), after the content was checked. Do not use
// O_TRUNC or remove(): they free the space of the file before the directory entry changes. If the power
// is lost in between, other files can overwrite it.
bool Services::FileService::writeFile(const char *fileName, const String& content)
{
	loadVolume();
	FsFile file = _sd.open(fileName, O_RDWR | O_CREAT);
	bool isWritten = file
		&& markAsUnfinished(file)
		&& file.seekSet(0)
		&& file.write(content.c_str(), content.length()) == content.length()
		&& hasContent(file, content)
		&& file.close();
	if (!isWritten)
	{
		// Do not close the file, because that would store its length.
		reloadVolume();
	}
	return isWritten;
}

bool Services::FileService::writeFile(const char *path, const char *fileName, const String& content)
{
	if(createDirectory(path) && _sd.open(path, O_DIRECTORY))
	{
		return writeFile((String(path) + String(fileName)).c_str(), content);
	}
	return false;
}

bool Services::FileService::clearFile(const char *fileName)
{
	loadVolume();
	FsFile file = _sd.open(fileName, O_RDWR);
	bool isCleared = file && markAsUnfinished(file) && file.close();
	if (!isCleared)
	{
		reloadVolume();
	}
	return isCleared;
}

bool Services::FileService::markAsUnfinished(FsFile& file)
{
	return file.fileSize() <= _unfinishedFileSize || file.truncate(_unfinishedFileSize);
}

bool Services::FileService::hasContent(FsFile& file, const String& content)
{
	if (!file.seekSet(0))
	{
		return false;
	}
	for (uint32_t i = 0; i < content.length(); i++)
	{
		if (file.read() != (uint8_t)content[i])
		{
			return false;
		}
	}
	return true;
}

bool Services::FileService::createFile(const char *fileName)
{
    FsFile file;
    if(file.open(fileName, O_RDWR | O_CREAT | O_AT_END | O_TRUNC))
    {
        file.close();
        return true;
    }
    return false;
}

bool Services::FileService::createFile(const char *path, const char *fileName)
{
    return createDirectory(path) && _sd.open(path, O_DIRECTORY) && createFile((String(path) + String(fileName)).c_str());
}

bool Services::FileService::setFileTimestamp(const char* fileName, tm time)
{
	SdFile file;
	if (file.open(fileName, O_WRITE)) 
	{
		file.timestamp(T_CREATE, (uint16_t)time.tm_year + 1900, (uint8_t)time.tm_mon + 1, (uint8_t)time.tm_mday, (uint8_t)time.tm_hour, (uint8_t)time.tm_min, (uint8_t)time.tm_sec);
		file.timestamp(T_WRITE, (uint16_t)time.tm_year + 1900, (uint8_t)time.tm_mon + 1, (uint8_t)time.tm_mday, (uint8_t)time.tm_hour, (uint8_t)time.tm_min, (uint8_t)time.tm_sec);
		file.close();
		return true;
	}
	return false;
}

void Services::FileService::deleteFilesOlderThanDate(String directory, tm selectedDate, String ignoreFiles [], uint16_t ignoreFilesCount)
{
	LinkedList<Helpers::FileInfo>* filesForDelete = getFilesOlderThanDate(directory, selectedDate);

	FsFile fatDirectory = _sd.open(directory);
	if(fatDirectory && filesForDelete->size() > 0)
	{
		for(int i = 0; i < filesForDelete->size(); i++)
		{
			if(_sd.exists(directory + filesForDelete->get(i).name))
			{
				bool isIgnoredFile = false;
				for(int j = 0; j < ignoreFilesCount; j++)
				{
					if(ignoreFiles[j] == filesForDelete->get(i).name)
					{
						isIgnoredFile = true;
					}
				}
				if(!isIgnoredFile)
				{
					_sd.remove(directory + filesForDelete->get(i).name);
				}
			}
		}
		fatDirectory.close();
	}
	filesForDelete->clear();
	delete filesForDelete;
}
