#include <Geode/Bindings.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(MenuLayer) {
    void onNews(CCObject*) {
        FLAlertLayer::create(
            "Build.geode",
            "Build.geode is installed! The Export Manager is the first feature in development.",
            "OK"
        )->show();
    }
};
