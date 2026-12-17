#include <uwf/vulkan.hpp>
static_assert(uwf::vulkan::required_extensions(uwf::Backend::headless).size()==2);
