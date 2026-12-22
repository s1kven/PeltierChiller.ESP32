#pragma once

#ifndef _BaseRequest_
#define _BaseRequest_ 
#if defined(ARDUINO) && ARDUINO >= 100
#include "Arduino.h"
#else
#include "WProgram.h"
#endif

#include "Communication/Abstractions/BaseDeserializableObject.h"
#include "Communication/Enums/RequestType.cpp"

namespace Communication
{
	namespace Models
	{
		namespace Requests
		{
			class BaseRequest : public Communication::Abstractions::BaseDeserializableObject
			{
			private:
				Communication::Enums::RequestType _commandType;

			protected:
				BaseRequest(Communication::Enums::RequestType commandType);
				void init() override;

			public:
				virtual ~BaseRequest() = default;
				virtual void invoke() = 0;
				virtual void clear() = 0;
				virtual bool isIndependentToConfig() = 0;
				Communication::Enums::RequestType getCommandType();
			};
		}
	}
}
#endif