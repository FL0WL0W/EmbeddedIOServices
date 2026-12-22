#include <algorithm>
#include "AggregateCommunicationService.h"
#include "CommunicationService_ISOTP.h"
#include "ICANService.h"

#ifdef ICANSERVICE_H
namespace EmbeddedIOServices
{	
	ICANService::~ICANService()
	{
		for(const auto& service : _isotpServices)
		{
			delete service;
		}
	}

	can_receive_callback_id_t ICANService::RegisterReceiveCallBack(const CANIdentifier_t identifier, const CANIdentifier_t mask, can_receive_mask_callback_t receiveCallBack)
	{
		const can_receive_callback_mask_t can_receive_callback_mask = { identifier, mask, receiveCallBack };
		_receiveCallBackMaskMap.insert({ _nextId, can_receive_callback_mask });
		return _nextId++;
	}

	can_receive_callback_id_t ICANService::RegisterReceiveCallBack(const CANIdentifier_t identifier, can_receive_callback_t receiveCallBack)
	{
		std::shared_ptr<can_receive_callback_t> receiveCallBackShared = std::make_shared<can_receive_callback_t>(receiveCallBack);
		_receiveCallBackIdentifierIndex.insert({ identifier, receiveCallBackShared });
		_receiveCallBackMap.insert({ _nextId, receiveCallBackShared });
		return _nextId++;
	}

	void ICANService::UnRegisterReceiveCallBack(can_receive_callback_id_t receiveCallBackId)
	{
		_receiveCallBackMaskMap.erase(receiveCallBackId);

		auto find = _receiveCallBackMap.find(receiveCallBackId);
		if (find != _receiveCallBackMap.end()) 
		{
			for (auto next = _receiveCallBackIdentifierIndex.begin(); next != _receiveCallBackIdentifierIndex.end();) 
			{
				if (next->second == find->second) 
				{
					next = _receiveCallBackIdentifierIndex.erase(next);
					continue;
				}
				++next;
			}
			_receiveCallBackMap.erase(find);
		}
	}

	void ICANService::UnRegisterReceiveCallBack(const CANIdentifier_t identifier, const CANIdentifier_t mask)
	{
		for (auto next = _receiveCallBackMaskMap.begin(); next != _receiveCallBackMaskMap.end();) 
		{
			if (next->second.Identifier == identifier && next->second.Mask == mask) 
			{
				next = _receiveCallBackMaskMap.erase(next);
				continue;
			}
			++next;
		}
	}

	void ICANService::UnRegisterReceiveCallBack(const CANIdentifier_t identifier)
	{
		for (auto find = _receiveCallBackIdentifierIndex.find(identifier); find != _receiveCallBackIdentifierIndex.end() && find->first == identifier;) 
		{
			for (auto next = _receiveCallBackMap.begin(); next != _receiveCallBackMap.end();) 
			{
				if (next->second == find->second) 
				{
					next = _receiveCallBackMap.erase(next);
					continue;
				}
				++next;
			}
			find = _receiveCallBackIdentifierIndex.erase(find);
		}
	}

	ICommunicationService *ICANService::GetISOTPService(const CANIdentifier_t listenId, const CANIdentifier_t transmitId, ITimerService * const timerService)
	{
		CommunicationService_ISOTP *isotpService = nullptr;

		for(const auto& service : _isotpServices)
		{
			if(service->ListenId == listenId && service->TransmitId == transmitId)
			{
				isotpService = service;
				break;
			}
		}

		if(isotpService == nullptr)
		{
			isotpService = new CommunicationService_ISOTP(this, timerService, listenId, transmitId);
			ConfigureISOTPService(*isotpService);
			_isotpServices.push_back(isotpService);
		}

		return isotpService;
	}

	void ICANService::Receive(const CANIdentifier_t identifier, const CANData_t data, const uint8_t dataLength)
	{
		const can_send_callback_t send = [this](const CANIdentifier_t identifier, const CANData_t data, const uint8_t dataLength) { Send(identifier, data, dataLength); };
		
		auto range = _receiveCallBackIdentifierIndex.equal_range(identifier);
		for (auto find = range.first; find != range.second; ++find) 
		{
			(*find->second)(send, data, dataLength );
		}

		for (auto next = _receiveCallBackMaskMap.begin(); next != _receiveCallBackMaskMap.end(); ++next) 
		{
			if ((next->second.Identifier & next->second.Mask) == (identifier & next->second.Mask))
			{
				next->second.CallBack(send, identifier, data, dataLength);
			}
		}
	}
}
#endif
