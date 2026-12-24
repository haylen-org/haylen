#include "3d/physics/jolt/StepJobs3D.hpp"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsUpdateContext.h>

#include <algorithm>
#include <stdexcept>

#include "haylen/core/JobSystem.hpp"

namespace haylen::physics3d::jolt {

StepJobs3D::StepJobs3D(core::JobSystem* jobSystem, int threadCount) : JobSystemWithBarrier(kMaxBarriers), system(jobSystem), threads(threadCount) {
    jobs.Init(kMaxJobs, kMaxJobs);
}

StepJobs3D::~StepJobs3D() = default;

void StepJobs3D::setParallel(bool value, int collisionSteps) noexcept {
    if (!value || system == nullptr || system->getWorkerCount() == 0) {
        stepThreads = 1;
        return;
    }

    const int room = static_cast<int>(kMaxJobs) / collisionSteps;
    const int fitting = std::max((room - kSingleJobs) / kThreadJobs, 1);
    stepThreads = std::min({threads, fitting, JPH::PhysicsUpdateContext::cMaxConcurrency});
}

int StepJobs3D::GetMaxConcurrency() const noexcept {
    return stepThreads;
}

// The threads of a step keep its jobs within the free list, so a full list is a defect that ends the app with its reason.
StepJobs3D::Job* StepJobs3D::allocateJob(const char* name, JPH::ColorArg color, const JobFunction& function, JPH::uint32 dependencies) {
    const JPH::uint32 index = jobs.ConstructObject(name, color, this, function, dependencies);
    if (index == JPH::FixedSizeFreeList<Job>::cInvalidObjectIndex) {
        throw std::length_error("A step of a 3D physics world made more jobs than its job system holds.");
    }

    return &jobs.Get(index);
}

StepJobs3D::JobHandle StepJobs3D::CreateJob(const char* name, JPH::ColorArg color, const JobFunction& function, JPH::uint32 dependencies) noexcept {
    Job* job = allocateJob(name, color, function, dependencies);
    JobHandle handle(job);
    if (dependencies == 0) {
        QueueJob(job);
    }

    return handle;
}

void StepJobs3D::CreateJobs(const char* name, JPH::ColorArg color, const JobFunction& function, JobHandle* handles, JPH::uint32 count, JPH::uint32 dependencies) noexcept {
    for (JPH::uint32 index = 0; index < count; ++index) {
        handles[index] = JobHandle(allocateJob(name, color, function, dependencies));
    }

    if (dependencies == 0) {
        for (JPH::uint32 index = 0; index < count; ++index) {
            QueueJob(handles[index].GetPtr());
        }
    }
}

// A job that is not posted waits in its barrier, where the thread that steps the world runs it.
void StepJobs3D::QueueJob(Job* job) noexcept {
    if (stepThreads == 1) {
        return;
    }

    system->schedule(PostedJob{.owner = shared_from_this(), .job = JobHandle(job)});
}

void StepJobs3D::QueueJobs(Job** queued, JPH::uint count) noexcept {
    for (JPH::uint index = 0; index < count; ++index) {
        QueueJob(queued[index]);
    }
}

void StepJobs3D::FreeJob(Job* job) noexcept {
    jobs.DestructObject(job);
}

void StepJobs3D::PostedJob::operator()() const {
    job.GetPtr()->Execute();
}

} // namespace haylen::physics3d::jolt
