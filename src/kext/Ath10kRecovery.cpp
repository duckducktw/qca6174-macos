#include "Ath10kPCIDevice.hpp"
#include <libkern/OSAtomic.h>

// "No suspend pending" is as admissible as the PM dispatcher's admitted-on state
// (2). This VM never produces the power notification that promotes _powerIOBlock to
// 2, so requiring powerRestartAllowed() alone made every rematch refuse (measured:
// the runtime-stop hook fired, Ath10kRuntimeRestarts=1, and nothing else happened).
void Ath10kPCIDevice::queueWakeRecovery()
{
    // The power dispatcher owns the producer barrier. Read scheduler state
    // under its lock; all detailed hardware checks happen on radio below.
    auto note=[&](const char *why){
        if(IOService *probe=getProvider()){char v[96];
            snprintf(v,sizeof(v),"lock=%u started=%u call=%u stopping=%u block=%u budget=ok (%s)",
                _deferredProbeLock?1u:0u,_deferredProbeStarted?1u:0u,_wakeRecoveryCall?1u:0u,
                _deferredProbeStopping?1u:0u,static_cast<unsigned>(_powerIOBlock),why);
            probe->setProperty("Ath10kWakeRecoveryWhy",v);}
    };
    if(!_deferredProbeLock){note("no-lock");return;}
    if(!(powerRestartAllowed() || !powerIOBlocked())){note("power-blocked");return;}
    IOLockLock(_deferredProbeLock);
    if(!_deferredProbeStopping && _deferredProbeStarted && _wakeRecoveryCall &&
       (powerRestartAllowed() || !powerIOBlocked())){
        ++_wakeRecoveryGeneration;
        if(!_wakeRecoveryPending){
            _wakeRecoveryPending=true;retain();thread_call_enter(_wakeRecoveryCall);
        }
    } else {
        note("inner-gate");
    }
    IOLockUnlock(_deferredProbeLock);
}
IOReturn Ath10kPCIDevice::prepareWakeRecovery(OSObject *owner,void *output,void *,void *,void *)
{
    auto self=OSDynamicCast(Ath10kPCIDevice,owner);
    if(!self || !output)return kIOReturnBadArgument;
    if(!(self->powerRestartAllowed() || !self->powerIOBlocked()) || !self->_deferredProbeStarted || self->isInactive() || self->_reprobeRequested || !self->_pci || self->_pci->isInactive() ||
       self->_systemSuspended || !self->_power.deviceOn || self->_power.rootSleeping || !self->_power.needsRestart)
        return kIOReturnNotReady;
    if(self->_dmaQuarantine || self->_wmiLive.active || self->_runtimeActive || self->_runtimeInterruptsEnabled ||
       self->_irqRegistered || self->_irqEnabled || self->_intxConfigChanged ||
       (self->_aspmDisableAttempted && !self->_aspmRestoreSucceeded) ||
       (self->_pcieParityAttempted && !self->_pcieParityRestored)){
        self->setProperty("Ath10kWakeRecovery","retirement-not-verified");return kIOReturnNotReady;
    }
    // Linearization point. A sleep/off queued before this changes the same
    // word and vetoes recovery. After commit, retirement is irreversible and
    // the new instance must obey its parent's current power permission.
    if(!OSCompareAndSwap(2,3,&self->_powerIOBlock))return kIOReturnAborted;
    self->_reprobeRequested=true;
    self->_pci->retain();*static_cast<IOService **>(output)=self->_pci;
    return kIOReturnSuccess;
}
void Ath10kPCIDevice::wakeRecoveryCall(thread_call_param_t context,thread_call_param_t)
{
    auto self=static_cast<Ath10kPCIDevice *>(context);
    IOLockLock(self->_deferredProbeLock);
    const auto generation=self->_wakeRecoveryGeneration;
    const bool stopping=self->_deferredProbeStopping;
    IOLockUnlock(self->_deferredProbeLock);
    IOService *provider=nullptr;
    if(!stopping){
        IOLockLock(self->_probePowerLock);
        if(auto loop=self->getWorkLoop())loop->runAction(prepareWakeRecovery,self,&provider);
        IOLockUnlock(self->_probePowerLock);
    }
    IOLockLock(self->_deferredProbeLock);
    if(!provider && !self->_deferredProbeStopping && generation!=self->_wakeRecoveryGeneration &&
       (self->powerRestartAllowed() || !self->powerIOBlocked())){
        // A new eligible wake arrived while this attempt was pending. Transfer
        // the existing job reference to the resubmitted ONCE callback.
        thread_call_enter(self->_wakeRecoveryCall);IOLockUnlock(self->_deferredProbeLock);return;
    }
    // Hand cancellation ownership off BEFORE terminate can invoke stop. Stop
    // may free this call, but the callback owns self until its final release.
    self->_wakeRecoveryPending=false;
    IOLockWakeup(self->_deferredProbeLock,&self->_wakeRecoveryPending,false);
    IOLockUnlock(self->_deferredProbeLock);
    if(provider){
        provider->setProperty("Ath10kRecoveryPhase","wake-rematch-requested");
        if(!self->terminate(kIOServiceRequired))
            provider->setProperty("Ath10kRecoveryPhase","wake-terminate-rejected");
        provider->release();
    }
    self->release(); // No access to self or the thread call after this point.
}
void Ath10kPCIDevice::cancelWakeRecovery()
{
    if(!_deferredProbeLock)return;
    IOLockLock(_deferredProbeLock);_deferredProbeStopping=true;
    bool releaseJob=false;
    if(_wakeRecoveryCall && thread_call_cancel(_wakeRecoveryCall) && _wakeRecoveryPending){
        _wakeRecoveryPending=false;releaseJob=true;
    }
    while(_wakeRecoveryPending)IOLockSleep(_deferredProbeLock,&_wakeRecoveryPending,THREAD_UNINT);
    auto call=_wakeRecoveryCall;_wakeRecoveryCall=nullptr;
    IOLockUnlock(_deferredProbeLock);
    if(call)thread_call_free(call);
    if(releaseJob)release(); // May destroy this object; no later access.
}

// Direct recovery for a runtime stop.
//
// The sleep/wake rematch path (queueWakeRecovery -> prepareWakeRecovery) refuses
// without the PM dispatcher's admitted-on state, and this VM never produces it, so a
// stopped runtime stayed stopped even after the hook reported
// Ath10kRuntimeRestart="requested" (measured v310-v312). This path does what
// requestDeviceRestart() does - latch the intent, terminate, let IOKit rematch the
// PCI device - but without the app-path and PM gates, and off the work loop so
// stop() can never release a gate that is still executing.
void Ath10kPCIDevice::runtimeRecoverCall(thread_call_param_t context, thread_call_param_t)
{
    auto *self = static_cast<Ath10kPCIDevice *>(context);
    if (self == nullptr) return;
    if (self->_deferredProbeStopping || self->_systemSuspended) return;
    if (self->_wmiLive.active) return;                 // already rebuilt
    if (self->_pci == nullptr || self->_pci->isInactive()) return;
    self->_reprobeRequested = true;
    self->_power.needsRestart = true;
    IOService *probe = self->getProvider();
    if (probe != nullptr) probe->setProperty("Ath10kRecoveryPhase", "runtime-terminate-requested");
    if (!self->terminate(kIOServiceRequired)) {
        self->_reprobeRequested = false;
        if (probe != nullptr) probe->setProperty("Ath10kRecoveryPhase", "runtime-terminate-rejected");
    }
}
