#include "CacheComparison.h"

void CacheComparison::Sample::setup(){
	object = new MyTexturedObject();
	object->TexturedObject::setup(1, TEXTURE_ORIGINAL);
	listeners.push(object->textureReadyToDraw.newListener([this](TexturedObject::TextureEventArg & event){
		drawableMs = event.elapsedTime * 1000;
		firstFrame = ofGetElapsedTimef();
	}));
	listeners.push(object->textureLoaded.newListener([this](TexturedObject::TextureEventArg & event){
		failed = !event.loadedOk;
		loadedMs = event.elapsedTime * 1000;
	}));
}

void CacheComparison::Sample::release(){
	if(object->getRetainCount() == 0) return;
	object->releaseTexture(TEXTURE_ORIGINAL, 0, 0);
	// Process the release first. A request in the same batch would keep the GPU copy.
	object->update(ofGetElapsedTimef());
}

void CacheComparison::Sample::request(const MyTexturedObject & source, int filter){
	release();
	frames.clear();
	drawableMs = loadedMs = -1;
	failed = false;
	object->copySource(source);
	object->setResizeQuality(filter);
	object->requestTexture(TEXTURE_ORIGINAL, 0, false, true);
	object->update(ofGetElapsedTimef());
}

void CacheComparison::Sample::update(float now){
	if(loadedMs >= 0) return;
	object->update(now);
	if(failed || !object->isReadyToDraw()) return;

	// Record only mip levels that a real draw could have sampled that frame.
	auto * texture = object->getRealTexture();
	int level = 0;
	texture->bind();
	glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, &level);
	texture->unbind();
	if(frames.empty() || frames.back().level != level){
		const float ms = loadedMs >= 0 ? loadedMs : drawableMs + std::max(0.f, now - firstFrame) * 1000;
		frames.push_back({ms, level});
	}
}

void CacheComparison::Sample::setLevel(int level){
	auto * texture = object->getRealTexture();
	texture->bind();
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, level);
	texture->unbind();
}

void CacheComparison::setup(const vector<MyTexturedObject *> & sources){
	off.setup();
	on.setup();
	float largest = 0;
	for(auto * source : sources){
		const auto size = source->getTextureDimensions(TEXTURE_ORIGINAL, 0);
		if(size.x * size.y > largest){
			largest = size.x * size.y;
			selected = names.size();
		}
		names.push_back(ofFilePath::getFileName(source->getLocalTexturePath(TEXTURE_ORIGINAL, 0)));
	}

	ofxDearImGui::Settings settings;
	settings.iniPath.clear();
	settings.docking = false;
	if(!gui.setup(settings)) return;
	gui.loadFont("fonts/Rubik-Regular.ttf", 17, true);
	heading = gui.loadFont("fonts/Rubik-Medium.ttf", 17);
	ImGui::StyleColorsDark();
	auto & style = ImGui::GetStyle();
	style.WindowPadding = ImVec2(10, 10);
	style.FontScaleMain = .8f;
	style.FramePadding = ImVec2(10, 3);
	style.ItemSpacing = ImVec2(4, 4);
	style.ItemInnerSpacing = ImVec2(4, 2);
	style.IndentSpacing = 12;
	style.GrabMinSize = 15;
	style.ScrollbarSize = 10;
	style.WindowBorderSize = style.ChildBorderSize = style.FrameBorderSize = 0;
	style.ChildRounding = style.FrameRounding = style.MenuItemRounding = 5;
	style.PopupRounding = style.WindowRounding = 6;
	style.GrabRounding = 4;
	style.Colors[ImGuiCol_Border] = ImVec4(0, 0, 0, .4f);
	style.Colors[ImGuiCol_WindowBg].w = 1;
	style.Colors[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, .12f);
	style.AntiAliasedLines = style.AntiAliasedLineEnds = style.AntiAliasedFill = false;
}

void CacheComparison::reload(){
	if(!loading) requested = true;
}

void CacheComparison::hide(){
	playing = requested = false;
	repeatAt = replayAt = duration = playhead = 0;
	for(auto * sample : {&off, &on}){
		sample->release();
		sample->frames.clear();
		sample->loadedMs = sample->drawableMs = -1;
	}
}

void CacheComparison::update(const vector<MyTexturedObject *> & sources, int filter, uint64_t budget){
	if(names.empty()) return;
	const float now = ofGetElapsedTimef();
	if(requested || (repeatAt > 0 && now >= repeatAt)){
		auto * queue = ProgressiveTextureLoadQueue::instance();
		if(queue->getNumPendingTextures()) return;
		requested = playing = false;
		repeatAt = replayAt = duration = playhead = 0;
		++run;
		loading = true;
		// The queue captures the setting when TexturedObject::update enqueues each request.
		queue->setMipmapCache("", 0);
		off.request(*sources[selected], filter);
		queue->setMipmapCache(directory, budget);
		on.request(*sources[selected], filter);
		return;
	}

	if(loading){
		off.update(now);
		on.update(now);
		if(off.loadedMs < 0 || on.loadedMs < 0) return;
		loading = false;
		duration = std::max(off.loadedMs, on.loadedMs);
		playhead = duration;
		ofLogNotice("CacheComparison") << names[selected] << " run " << run
			<< " drawable / full (ms), cache off " << off.drawableMs << " / " << off.loadedMs
			<< ", cache on " << on.drawableMs << " / " << on.loadedMs;
		if(off.failed || on.failed) return;
		if(run == 1){
			repeatAt = now + 1.5f; // Give the background writer time to publish.
		}else{
			replayAt = now + .5f; // Show the live full-resolution frame before rewinding.
		}
	}else if(replayAt > 0 && now >= replayAt){
		replayAt = playhead = 0;
		playing = true;
	}else if(playing){
		playhead = std::min(duration, playhead + float(ofGetLastFrameTime()) * duration / 5.f);
		if(playhead >= duration) playing = false;
	}
}

void CacheComparison::drawSample(Sample & sample, const char * title, float width, float height){
	ImGui::BeginChild(title, ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PushFont(heading, 21);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();

	int level = -1;
	for(auto & frame : sample.frames){
		if(loading || frame.ms <= playhead) level = frame.level;
	}
	const char * state = sample.failed ? "Failed" : level < 0 ? "Waiting for pixels" :
		level == 0 ? "Full resolution" : "Preview";
	ImGui::SameLine(0, 14);
	ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark), "%s", state);
	if(level > 0){
		auto * texture = sample.object->getRealTexture();
		ImGui::SameLine();
		ImGui::TextDisabled(" / mip %d  (%d x %d)", level,
			std::max(1, int(texture->getWidth()) >> level), std::max(1, int(texture->getHeight()) >> level));
	}

	const auto start = ImGui::GetCursorScreenPos();
	const float w = ImGui::GetContentRegionAvail().x;
	const float h = std::max(40.f, ImGui::GetContentRegionAvail().y - 62);
	auto * draw = ImGui::GetWindowDrawList();
	draw->AddRectFilled(start, ImVec2(start.x + w, start.y + h), IM_COL32(8, 8, 8, 255), 5);
	if(level >= 0 && !sample.failed){
		auto * texture = sample.object->getRealTexture();
		if(!loading) sample.setLevel(level);
		const float scale = std::min(w / texture->getWidth(), h / texture->getHeight());
		const float tw = texture->getWidth() * scale, th = texture->getHeight() * scale;
		const ImVec2 pos(start.x + (w - tw) / 2, start.y + (h - th) / 2);
		draw->AddImage((ImTextureID)texture->getTextureData().textureID, pos, ImVec2(pos.x + tw, pos.y + th));
	}else{
		auto size = ImGui::CalcTextSize(state);
		draw->AddText(ImVec2(start.x + (w - size.x) / 2, start.y + (h - size.y) / 2),
					  ImGui::GetColorU32(ImGuiCol_TextDisabled), state);
	}
	ImGui::Dummy(ImVec2(w, h + 6));

	auto timing = [](float ms){ return ms < 0 ? string("--") : ofToString(ms, 1) + " ms"; };
	ImGui::Text("First drawable   %s", timing(sample.drawableMs).c_str());
	ImGui::SameLine(w / 2);
	ImGui::Text("Fully loaded   %s", timing(sample.loadedMs).c_str());
	if(duration > 0 && !sample.failed){
		const auto bar = ImGui::GetCursorScreenPos();
		const float ready = bar.x + w * sample.loadedMs / duration;
		const float preview = sample.drawableMs < 0 ? ready : bar.x + w * sample.drawableMs / duration;
		draw->AddRectFilled(bar, ImVec2(ready, bar.y + 9), ImGui::GetColorU32(ImGuiCol_FrameBg), 3);
		draw->AddRectFilled(ImVec2(preview, bar.y), ImVec2(ready, bar.y + 9), ImGui::GetColorU32(ImGuiCol_CheckMark), 3);
		const float cursor = bar.x + w * playhead / duration;
		draw->AddLine(ImVec2(cursor, bar.y - 2), ImVec2(cursor, bar.y + 11), IM_COL32_WHITE, 2);
		ImGui::Dummy(ImVec2(w, 12));
	}
	ImGui::EndChild();
}

void CacheComparison::draw(bool & showComparison){
	if(!gui.begin()) return;
	const auto size = ImGui::GetIO().DisplaySize;
	ImGui::SetNextWindowPos(ImVec2(0, 0));
	ImGui::SetNextWindowSize(size);
	ImGui::Begin("Mipmap cache", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
	ImGui::PushFont(heading, 26);
	ImGui::TextUnformatted("Mipmap cache");
	ImGui::PopFont();
	ImGui::SameLine(0, 18);
	ImGui::TextDisabled("ofxTexturedObject");
	ImGui::SameLine(std::max(350.f, size.x - 164));
	if(ImGui::Button("Moving objects  [M]")) showComparison = false;
	ImGui::Separator();
	if(names.empty()){
		ImGui::Text("Add JPEG or PNG files to bin/data/images and restart.");
	}else{
		ImGui::BeginDisabled(loading);
		ImGui::SetNextItemWidth(std::min(320.f, size.x * .34f));
		if(ImGui::BeginCombo("##image", names[selected].c_str())){
			for(int i = 0; i < (int)names.size(); ++i){
				if(ImGui::Selectable(names[i].c_str(), i == selected) && i != selected){
					selected = i;
					run = 0;
					reload();
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		if(ImGui::Button("Reload pair  [Space]")) reload();
		ImGui::EndDisabled();
		ImGui::SameLine(0, 12);
		ImGui::TextDisabled("Run %d   %s", run, loading ? "Loading" : repeatAt > 0 ? "Reloading shortly" : "");
		if(!loading && !off.failed && !on.failed && off.drawableMs >= 0 && on.drawableMs >= 0){
			const float delta = off.drawableMs - on.drawableMs;
			ImGui::SameLine(0, 12);
			ImGui::Text("First drawable with cache   %.1f ms %s", std::abs(delta), delta >= 0 ? "earlier" : "later");
		}
		ImGui::Spacing();
		const float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * .5f;
		const float height = std::max(180.f, ImGui::GetContentRegionAvail().y - 76.f);
		drawSample(off, "Cache off", width, height);
		ImGui::SameLine();
		drawSample(on, "Disk cache on", width, height);

		ImGui::BeginDisabled(loading || duration <= 0 || off.failed || on.failed || off.frames.empty() || on.frames.empty());
		if(ImGui::Button(playing ? "Pause" : "Slow replay", ImVec2(110, 0))){
			if(playhead >= duration) playhead = 0;
			playing = !playing;
			repeatAt = replayAt = 0;
		}
		ImGui::SameLine();
		if(ImGui::Button("First preview")){
			playhead = std::min(off.frames.front().ms, on.frames.front().ms);
			playing = false;
			repeatAt = replayAt = 0;
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-1);
		if(ImGui::SliderFloat("##time", &playhead, 0, std::max(duration, .01f), "%.1f ms")){
			playing = false;
			repeatAt = replayAt = 0;
		}
		ImGui::EndDisabled();
		ImGui::TextWrapped("Drag to inspect the recorded mip levels. Blue marks the time between first drawable and full resolution.");
		ImGui::TextDisabled("Both sides decode the original. The right side saves smaller levels to disk and reuses them on later loads.");
	}
	ImGui::End();
	gui.end();
	// ImGui submits the image commands in end(). Leave the full textures intact.
	if(!loading && duration > 0){
		if(!off.failed) off.setLevel(0);
		if(!on.failed) on.setLevel(0);
	}
}

void CacheComparison::exit(){
	for(auto * sample : {&off, &on}){
		sample->listeners.unsubscribeAll();
		sample->object->waitForThread();
		sample->object->deleteWithGC();
	}
}
