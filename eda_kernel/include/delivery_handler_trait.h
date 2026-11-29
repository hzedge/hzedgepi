// Copyright (c) 2026 hzedge. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef DELIVERY_HANDLER_TRAIT_H
#define DELIVERY_HANDLER_TRAIT_H

#include "deliverable.h"
#include "event.h"
#include "message.h"
#include "support/logger/logger.h"

class DeliveryHandlerTrait 
{
public:
    virtual ~DeliveryHandlerTrait() = 0;

    // Template design pattern
    void handleDelivery(const Deliverable& delivery) 
    {
        switch (delivery.getTag()) 
        {
        // The binding between Tag and Data is an invariant, static_cast is safe
        case Deliverable::EVENT:
            handleEvent(static_cast<const Event&>(delivery));
            break;

        case Deliverable::MESSAGE:
            handleMessage(static_cast<const Message&>(delivery));
            break;

        default:
            logError("DeliveryHandlerTrait::handleDelivery() invalid deliverable type");
            break;
        }
    }

protected:
    virtual void handleEvent(const Event& event) 
    {
        logError("DeliveryHandlerTrait::handleEvent() not implemented");
    }

    virtual void handleMessage(const Message& message) 
    {
        logError("DeliveryHandlerTrait::handleMessage() not implemented");
    }
};

inline DeliveryHandlerTrait::~DeliveryHandlerTrait() = default;

#endif // DELIVERY_HANDLER_TRAIT_H 