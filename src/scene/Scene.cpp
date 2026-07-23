#include "Scene.h"

// Add a new virtual object to the scene
void Scene::addObject(const std::shared_ptr<VirtualObject>& obj) {
    objects_.push_back(obj);
}

// Remove an object by index (if valid)
void Scene::removeObject(int index) {
    if (index >= 0 && index < static_cast<int>(objects_.size())) {
        objects_.erase(objects_.begin() + index);
    }
}

// Return a const reference to all objects
const std::vector<std::shared_ptr<VirtualObject>>& Scene::objects() const {
    return objects_;
}
