//
//  TexturedObjectStats.cpp
//  CollectionTable
//
//  Created by Oriol Ferrer Mesià on 11/10/14.
//
//

#include "TexturedObjectStats.h"

namespace {
	constexpr std::chrono::seconds refreshInterval{15};
	constexpr size_t imagesPerFrame = 512;
}


TexturedObjectStats& TexturedObjectStats::one(){
	static TexturedObjectStats instance; // Instantiated on first use.
	return instance;
}


void TexturedObjectStats::addTextureObject(TexturedObject * obj){
	if(registrations.count(obj) == 0){
		// Put new objects before the cursor so they join the next scan.
		registrations.emplace(obj, objects.insert(objects.begin(), obj));
	}
}


void TexturedObjectStats::removeTextureObject(TexturedObject * obj){
	auto it = registrations.find(obj);
	if(it == registrations.end()){
		ofLogError("TexturedObjectStats") << "can't removeTextureObject() as it doesn't exist?";
		return;
	}
	if(it->second == nextObject){
		++nextObject;
		nextImage = 0;
	}
	objects.erase(it->second);
	registrations.erase(it);
}


void TexturedObjectStats::update(){
	lastSampleFrame = ofGetFrameNum();
	startScan(Clock::now());
	scanTextures(std::numeric_limits<size_t>::max());
}


void TexturedObjectStats::startScan(Clock::time_point now){
	pending = Totals{};
	nextObject = objects.begin();
	nextImage = 0;
	scanInProgress = true;
	lastScanStart = now;
}


void TexturedObjectStats::scanTextures(size_t imageBudget){
	TS_START("Texture Stats");
	// Each step visits one image (all its sizes) or skips one empty object.
	for(size_t i = 0; i < imageBudget && nextObject != objects.end(); ++i){
		const auto & object = **nextObject;
		const size_t imageCount = object.textures.empty() ? 0 : static_cast<size_t>(object.imageCount);
		if(nextImage < imageCount){
			const size_t first = nextImage++ * object.sizesPerImage;
			for(size_t slot = 0; slot < object.sizesPerImage; ++slot){
				const auto & unit = object.textures[first + slot];
				if(unit.loadCount <= 0) continue;

				++pending.loadedTexturesCount;
				++pending.countBySize[unit.size];
				const ofTexture * tex = unit.texture.get();
				if(!tex->isAllocated()) continue;

				++pending.loadedTextureRealCount;
				const auto & data = tex->texData;
				int channels = ofGetNumChannelsFromGLFormat(ofGetGLFormatFromInternal(data.glInternalFormat));
				uint64_t bytes = uint64_t(data.tex_w) * uint64_t(data.tex_h) * channels;
				// Estimate mipmap storage for this texture alone.
				pending.bytesInGPU += bytes + (tex->hasMipmap() ? bytes / 3 : 0);
			}
		}
		if(nextImage == imageCount){
			++nextObject;
			nextImage = 0;
		}
	}
	if(nextObject == objects.end()){
		cachedStats = formatStats(pending);
		scanInProgress = false;
	}
	TS_STOP("Texture Stats");
}


void TexturedObjectStats::draw(int x, int y){
	ofDrawBitmapStringHighlight(getStatsAsText(), x, y, ofColor::black, ofColor::yellow);
}


std::string TexturedObjectStats::getStatsAsText(){
	const uint64_t frame = ofGetFrameNum();
	if(frame != lastSampleFrame){
		lastSampleFrame = frame;
		if(!scanInProgress){
			const auto now = Clock::now();
			if(cachedStats.empty() || now - lastScanStart >= refreshInterval){
				startScan(now);
			}
		}
		if(scanInProgress){
			scanTextures(imagesPerFrame);
		}
	}
	return cachedStats.empty() ? "Collecting texture stats..." : cachedStats;
}


std::string TexturedObjectStats::formatStats(const Totals & totals){
	std::string msg = "Loaded Textures (retainCount): " + ofToString(totals.loadedTexturesCount) +
	"\nLoaded Textures (ofTexture*): " + ofToString(totals.loadedTextureRealCount);
	msg += "\nUsed Vram: " + bytesToHumanReadable(totals.bytesInGPU, 2);

	for(int i = 0; i < TEXTURE_OBJECT_NUM_SIZES; ++i){
		if(totals.countBySize[i] > 0){
			msg += "\n  +" + TexturedObject::toString((TexturedObjectSize)i) + ": " + ofToString(totals.countBySize[i]);
		}
	}
	return msg;
}


std::string TexturedObjectStats::bytesToHumanReadable(uint64_t bytes, int decimalPrecision){
	std::string ret;
	if (bytes < 1024) { //if in bytes range
		ret = ofToString(bytes) + " bytes";
	} else {
		if (bytes < 1048576ul) { //if in kb range
			ret = ofToString(bytes / float(1024), decimalPrecision) + " KB";
		} else {
			if (bytes < 1073741824ull) { //if in Mb range
				ret = ofToString(bytes / float(1048576ul), decimalPrecision) + " MB";
			} else {
				if (bytes < 1099511627776ull) { //if in Mb range
					ret = ofToString(bytes / float(1073741824ull), decimalPrecision) + " GB";
				} else {
					ret = ofToString(bytes / float(1099511627776ull), decimalPrecision) + " TB";
				}
			}
		}
	}
	return ret;
}
