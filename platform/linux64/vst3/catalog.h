#ifndef ARD_VST3_CATALOG_H
#define ARD_VST3_CATALOG_H
#include <string>
#include <vector>
namespace ard_vst3 {
struct Candidate {std::string bundle,module;};
bool nativeModule(const std::string &path);
std::vector<Candidate> scan(const std::vector<std::string> &roots);
std::vector<std::string> defaultRoots();
}
#endif
