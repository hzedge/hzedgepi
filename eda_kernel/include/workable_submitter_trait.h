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

#ifndef WORKABLE_SUBMITTER_TRAIT_H
#define WORKABLE_SUBMITTER_TRAIT_H

#include <memory>
#include <utility>
#include "workable.h"

class WorkableSubmitterTrait
{
public:
    WorkableSubmitterTrait() = default;
    virtual ~WorkableSubmitterTrait() = default;

protected:
    static std::shared_ptr<Work> makeWork(Work::Closure closure)
    {
        return Work::make(std::move(closure));
    }

    static std::shared_ptr<Workflow> makeWorkflow()
    {
        return Workflow::make();
    }

    virtual bool submitWorkable(std::shared_ptr<Workable> workable) = 0;
    virtual bool cancelWorkable(WorkHandle handle) = 0;
};

#endif // WORKABLE_SUBMITTER_TRAIT_H