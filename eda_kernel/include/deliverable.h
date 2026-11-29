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

#ifndef DELIVERABLE_H
#define DELIVERABLE_H

#include <cstdint>
#include <utility>
#include <any>

struct NullData
{
};

class Deliverable
{
public:
    enum Tag
    {
        EVENT,
        MESSAGE,
    };

    Deliverable(const Deliverable&) = delete;
    Deliverable& operator=(const Deliverable&) = delete;
    Deliverable(Deliverable&&) = delete;
    Deliverable& operator=(Deliverable&&) = delete;
    virtual ~Deliverable() = default;

    Tag getTag() const 
    { 
        return tag_; 
    }
    
    const std::any& getData() const 
    { 
        return data_; 
    }
    
    std::uint32_t getId() const
    {
        return id_;
    }

protected:
    Deliverable(Tag tag, std::uint32_t id, std::any data)
        : tag_(tag), id_(id), data_(std::move(data))
    {
    }

private:
    Tag tag_;
    const std::uint32_t id_;
    const std::any data_;
};

#endif // DELIVERABLE_H