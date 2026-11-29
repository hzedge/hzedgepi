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

#ifndef MESSAGE_SENDER_TRAIT_H
#define MESSAGE_SENDER_TRAIT_H

#include "message.h"

// MessageSenderTrait is an interface for sending messages
class MessageSenderTrait
{
public:
    MessageSenderTrait() = default;
    virtual ~MessageSenderTrait() = default;

protected:
    virtual void sendMessage(std::shared_ptr<const Message> message) = 0;
};

#endif // MESSAGE_SENDER_TRAIT_H