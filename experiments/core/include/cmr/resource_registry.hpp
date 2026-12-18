// Name-keyed resource class registry with generation-checked handles.
//
// Demonstrates two general engine techniques: (1) plugins register resource
// classes by *name* with a central factory, and (2) game code holds small
// value handles instead of raw pointers, so stale handles are detected.
// Ownership is explicit: the registry owns every resource (RAII).
#ifndef CMR_RESOURCE_REGISTRY_HPP_
#define CMR_RESOURCE_REGISTRY_HPP_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cmr {

class Resource {
 public:
  virtual ~Resource() = default;
  virtual const char* ClassName() const = 0;
};

struct Handle {
  std::uint32_t index = 0;
  std::uint32_t generation = 0;  // 0 means "null handle".
  explicit operator bool() const { return generation != 0; }
};

class ResourceRegistry {
 public:
  using Factory = std::function<std::unique_ptr<Resource>()>;

  // Registers a class factory. Returns false if the name is already taken.
  bool RegisterClass(const std::string& name, Factory factory);

  // Removes a class factory (e.g. when a plugin unloads). Existing resources
  // stay alive; they own their code via their own vtables, so the caller must
  // release them first if the plugin's code is going away.
  bool UnregisterClass(const std::string& name);

  // Creates a resource of the named class; null handle if unknown.
  Handle Create(const std::string& class_name);

  // Returns the resource or nullptr if the handle is null or stale.
  Resource* Get(Handle handle) const;

  // Destroys the resource; stale afterwards. Returns false if not valid.
  bool Destroy(Handle handle);

  std::size_t live_count() const { return live_; }

 private:
  struct Slot {
    std::unique_ptr<Resource> resource;
    std::uint32_t generation = 1;
  };

  std::unordered_map<std::string, Factory> factories_;
  std::vector<Slot> slots_;
  std::vector<std::uint32_t> free_list_;
  std::size_t live_ = 0;
};

}  // namespace cmr

#endif  // CMR_RESOURCE_REGISTRY_HPP_
