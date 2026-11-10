#pragma once
#include <memory>
#include <vector>
#include "../render/VirtualObject.h"

class Scene {
public:
    void addObject(const std::shared_ptr<VirtualObject>& obj);

    void removeObject(int index);

    const std::vector<std::shared_ptr<VirtualObject>>& objects() const;

private:
    std::vector<std::shared_ptr<VirtualObject>> objects_;
};
