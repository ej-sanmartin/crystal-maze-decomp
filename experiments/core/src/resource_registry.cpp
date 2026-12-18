#include "cmr/resource_registry.hpp"

namespace cmr {

bool ResourceRegistry::RegisterClass(const std::string& name,
                                     Factory factory) {
  return factories_.emplace(name, std::move(factory)).second;
}

bool ResourceRegistry::UnregisterClass(const std::string& name) {
  return factories_.erase(name) == 1;
}

Handle ResourceRegistry::Create(const std::string& class_name) {
  auto it = factories_.find(class_name);
  if (it == factories_.end()) {
    return {};
  }
  std::unique_ptr<Resource> resource = it->second();
  if (!resource) {
    return {};
  }
  std::uint32_t index;
  if (!free_list_.empty()) {
    index = free_list_.back();
    free_list_.pop_back();
  } else {
    index = static_cast<std::uint32_t>(slots_.size());
    slots_.emplace_back();
  }
  slots_[index].resource = std::move(resource);
  ++live_;
  return Handle{index, slots_[index].generation};
}

Resource* ResourceRegistry::Get(Handle handle) const {
  if (!handle || handle.index >= slots_.size()) {
    return nullptr;
  }
  const Slot& slot = slots_[handle.index];
  return slot.generation == handle.generation ? slot.resource.get() : nullptr;
}

bool ResourceRegistry::Destroy(Handle handle) {
  if (Get(handle) == nullptr) {
    return false;
  }
  Slot& slot = slots_[handle.index];
  slot.resource.reset();
  ++slot.generation;
  if (slot.generation == 0) {
    slot.generation = 1;  // Skip the null generation on wrap.
  }
  free_list_.push_back(handle.index);
  --live_;
  return true;
}

}  // namespace cmr
