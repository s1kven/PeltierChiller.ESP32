#pragma once

#ifndef _PwmService_
#define _PwmService_ 

#include <LinkedList.h>
#include "Communication/Models/Configurations/PwmsConfiguration.h"
#include "Models/PwmItem.h"
#include "TemperatureService.h"

extern Services::TemperatureService* _temperatureService;

namespace Services
{
	class PwmService
	{
	private:

		const uint32_t _maxTimeWithoutMeasurement = 10000;

		uint32_t _updatePwmDelay;
		// Below every load curve until the first measurement. Not a number means full speed.
		float _hotToRoomDeltaT = -INFINITY;
		uint32_t _measurementTimer;
		LinkedList<Models::PwmItem*>* _pwmItems;

		Communication::Models::Configurations::PwmsConfiguration* _configuration;

		void initConfiguration();
		void updateHotToRoomDeltaT();
		float getCurrentHotToRoomDeltaT();
		uint8_t getCurrentPwmValue(Models::PwmItem* currentItem, float deltaT);
		uint8_t convertPercentageToPwm(uint8_t percentageLoad);

	public:
		PwmService(uint32_t updatePwmDelay, Communication::Models::Configurations::PwmsConfiguration* configuration);
		void handlePwms(uint8_t currentChillerLoad);
		LinkedList<Models::PwmItem*>* getPwmItems();
		uint32_t getUpdatePwmDelay();
		void clear();
	};
}
#endif