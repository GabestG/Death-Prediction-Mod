#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include <Geode/modify/PlayLayer.hpp>
class $modify(MyPlayLayer, PlayLayer) {
	
	void Update(float death){
		PlayLayer::update(death);

		float percent = this->getCurrentPercent();
		log::info("Percent: {}", percent);
	}

	void OnPlayerDestroy(){
		log::info("Player died!");
	}
};