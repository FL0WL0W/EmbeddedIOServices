#include <algorithm>
#include <cstring>
#include "CommunicationHandler_Prefix.h"
#include <vector>
#include "CommunicationServiceShim.h"

#ifdef COMMUNICATIONHANDLER_PREFIX_H
namespace EmbeddedIOServices
{	
	communication_prefix_receive_callback_id_t CommunicationHandler_Prefix::RegisterReceiveCallBack(communication_receive_callback_t receiveCallBack, const void *prefix, const size_t prefixLength, const bool Buffered, const bool handlesData)
	{
		_receiveCallBackMap.insert({_nextId, communication_prefix_receive_callback_t(
				receiveCallBack,
				prefix,
				prefixLength,
				Buffered,
				handlesData
			)
		});
		return _nextId++;
	}

	void CommunicationHandler_Prefix::UnRegisterReceiveCallBack(communication_prefix_receive_callback_id_t receiveCallBackId)
	{
		_receiveCallBackMap.erase(receiveCallBackId);
	}

	void CommunicationHandler_Prefix::UnRegisterReceiveCallBack(const void *prefix, const size_t prefixLength)
	{
		//grab const iterators of the beginning and ending of the callback list
		auto begin = _receiveCallBackMap.begin();
		auto end = _receiveCallBackMap.end();

		while(true)
		{
			auto find = std::find_if(begin, end, [&](std::pair<communication_prefix_receive_callback_id_t, communication_prefix_receive_callback_t> next) {
				return prefixLength == next.second.PrefixLength && std::memcmp(prefix, next.second.Prefix, prefixLength) == 0;
			});

			if(find == end)
				return;

			_receiveCallBackMap.erase(find);
		}
	}

	size_t CommunicationHandler_Prefix::Receive(ICommunicationService *sendService, const void *data, size_t length)
	{
		size_t handled = 0;
		auto next = _receiveCallBackMap.begin();

		std::vector<uint8_t> response;
		void *prefix = nullptr;
		size_t prefixLength = 0;
		CommunicationServiceShim shim([&](const void *data, size_t length)
		{
			if(prefixLength > 0)
				response.insert(response.end(), static_cast<const uint8_t *>(prefix), static_cast<const uint8_t *>(prefix) + prefixLength);
			response.insert(response.end(), static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + length);
		}, sendService->Ready());

		while(next != _receiveCallBackMap.end() && length > handled) 
		{
			prefix = const_cast<void *>(next->second.Prefix);
			prefixLength = next->second.PrefixLength;
			if(prefixLength <= length - handled && std::memcmp(reinterpret_cast<const uint8_t *>(data) + handled, prefix, prefixLength) == 0)
			{
				//call the callback
				const size_t handledThisTime = next->second.CallBack(
					next->second.Buffered ? &shim : sendService,
					reinterpret_cast<const uint8_t *>(data) + handled + prefixLength, 
					length - handled - prefixLength
				);
				//if data was handled, go back to the beginning of the callback list
				if(!next->second.HandlesData || handledThisTime > 0)
				{
					//add to the amount of data handled
					handled += handledThisTime + prefixLength;
					next = _receiveCallBackMap.begin();
					continue;
				}
			}
			next++;
		}

		if(!response.empty() && sendService->Ready())
			sendService->Send(response.data(), response.size());

		//return the amount of data handled
		return handled;
	}
}
#endif
