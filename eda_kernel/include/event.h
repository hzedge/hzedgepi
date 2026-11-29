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

#ifndef EVENT_H
#define EVENT_H

#include <cstdint>
#include <memory>
#include <utility>
#include "deliverable.h"

class Event : public Deliverable
{
public:
    ~Event() override = default;

    template<typename T>
    static std::shared_ptr<const Event> makeEvent(uint32_t eventId, T&& data)
    {
        return std::shared_ptr<const Event>
        (
            new Event
            (
                eventId,
                std::any(std::in_place_type<std::decay_t<T>>, std::forward<T>(data))
            )
        );
    }

   private:
    Event(uint32_t eventId, std::any eventData)
        : Deliverable(Tag::EVENT, eventId, std::move(eventData))
    {
    }

};

#endif // EVENT_H