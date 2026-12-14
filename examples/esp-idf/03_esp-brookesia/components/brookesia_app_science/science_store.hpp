#pragma once
#include <string>
#include <vector>
#include <cstdint>
namespace science {
struct FormulaMeta {const char *category,*title,*formula;};
struct ElementMeta {const char *name,*symbol;uint8_t row,col,orbitals;};
extern const FormulaMeta formulas[];
extern const ElementMeta elements[];
int formulaCount();
constexpr int elementCount=118;
// An optional mounted-file path can be supplied when the SD hardware is ready.
// Invalid/missing external records fall back to the built-in library.
class Store {
public:
    void setExternalFile(const std::string &path) {path_=path;}
    bool read(int record,std::vector<std::string> &fields);
    bool usedExternal() const {return external_;}
private:
    std::string path_;
    bool external_=false;
};
}
