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

#ifndef MESSAGE_H
#define MESSAGE_H

#include <cstdint>
#include <memory>
#include <utility>
#include "deliverable.h"

class Message : public Deliverable
{
public:
    ~Message() override = default;

    template<typename T>
    static std::shared_ptr<const Message> makeMessage(uint32_t messageId, T&& data)
    {
        return std::shared_ptr<const Message>
        (
            new Message
            (
                messageId,
                std::any(std::in_place_type<std::decay_t<T>>, std::forward<T>(data))
            )
        );
    }

private:
    Message(uint32_t messageId, std::any eventData)
        : Deliverable(Tag::MESSAGE, messageId, std::move(eventData))
    {
    }
};

#endif // MESSAGE_H