#pragma once

#ifndef _FileService_
#define _FileService_ 
#if defined(ARDUINO) && ARDUINO >= 100
#include "Arduino.h"
#include <queue>
#else
#include "WProgram.h"
#endif

#include <LinkedList.h>
#include <SPI.h>
#include <SdFat.h>
#include "FreeStack.h"
#include "Helpers/FileInfo.h"
#include "TimeService.h"

extern Services::TimeService* _timeService;

namespace Services
{
	class FileService
	{
    private:
        SdFat _sd;
		bool _isCardInit = false;
		bool _isVolumeLoaded = false;

		// The length of a file that is being written, see writeFile
		static const uint32_t _unfinishedFileSize = 1;

		bool loadVolume();
		bool reloadVolume();
		bool markAsUnfinished(FsFile& file);
		bool hasContent(FsFile& file, const String& content);
		bool createDirectory(const char* directory);
		LinkedList<Helpers::FileInfo>* getFilesOlderThanDate(String directory, struct tm selectedDate);

	public:
		bool init(uint8_t cs);

		// Returns false if the file is unfinished or cannot be read to its end. If the file is missing,
		// the content is empty.
		bool readFile(const char* path, String& content);
		uint32_t appendFile(const char* fileName, String content);
		uint32_t appendFile(const char* path, const char* fileName, String content);
		uint32_t appendFile(const char* path, const char* fileName, std::queue<String>& content);
		// Returns true if the card contains exactly this content afterwards. If writing fails or the
		// power is lost, the file is unchanged or unfinished.
		bool writeFile(const char* fileName, const String& content);
		bool writeFile(const char* path, const char* fileName, const String& content);
		// Marks an existing file as unfinished.
		bool clearFile(const char* fileName);
		bool createFile(const char* fileName);
		bool createFile(const char* path, const char* fileName);
		bool setFileTimestamp(const char* fileName, tm time);
		void deleteFilesOlderThanDate(String directory, struct tm selectedDate, String ignoreFiles [], uint16_t ignoreFilesCount);
	};
}
#endif