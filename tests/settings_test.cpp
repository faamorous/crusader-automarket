#include "../src/settings.hpp"
#include <cassert>
#include <iostream>
#include <chrono>
int main() {
    using namespace settings;
    const auto path = fs::temp_directory_path() /
        ("automarket-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".json");
    Limits defaults{{"wood",{{"sale",500},{"buy",0}}},{"metal armor",{{"sale",500},{"buy",0}}}};
    for(auto& entry:defaults) {
        entry.second["enabled"]=1;
        entry.second["favorite"]=0;
    }
    Limits a=defaults;
    Repository r;
    using W=Repository::Write;
    assert(r.load(path,a)==Result::missing);
    assert(r.save(a)==W::saved);
    assert(r.save(a)==W::skipped);
    a["wood"]["enabled"]=0;
    a["wood"]["favorite"]=1;
    a["wood"]["sale"]=150;
    a["wood"]["buy"]=20;
    assert(r.save(a)==W::saved);
    Repository r2;
    auto b=defaults;
    assert(r2.load(path,b)==Result::loaded && a==b);
    assert(r2.save(defaults)==W::saved);
    assert(r.load(path,b)==Result::loaded && b==defaults);
    auto check_bad=[&](const std::string& text){
        std::ofstream(path,std::ios::binary)<<text;
        b=defaults;
        assert(r.load(path,b)==Result::invalid && b==defaults);
        assert(r.save(a)==W::skipped);
        assert(fs::file_size(path)==text.size());
    };
    check_bad("{");check_bad("");check_bad(encode(a)+"oops");check_bad("[]");
    check_bad(std::string(9999,'{'));
    auto bad=a;
    bad.erase("wood");check_bad(encode(bad));
    for(int value:{-1,19,501}) {
        bad=a;bad["wood"]["sale"]=value;check_bad(encode(bad));
    }
    auto fractional=encode(a);
    fractional.replace(fractional.find("150"),3,"150.5");
    check_bad(fractional);
    fs::remove(path);
    std::cout<<"Settings tests passed\n";
}
