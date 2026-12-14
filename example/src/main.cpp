#include "ofMain.h"
#include "ofApp.h"

#include "ofAppGLFWWindow.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

int main(){
	ofGLFWWindowSettings settings;
	settings.numSamples = 0;
	settings.setGLVersion(3, 2);
	settings.title = "ofxTexturedObject";
	settings.setSize(1220, 800);
	auto window = std::dynamic_pointer_cast<ofAppGLFWWindow>(ofCreateWindow(settings));
	if(!window) return 1;
	window->setMultiDisplayFullscreen(true);
	// GLFW uses logical window dimensions on Retina displays.
	glfwSetWindowSize(window->getGLFWWindow(), 1220, 800);
	ofRunApp(window, std::make_shared<ofApp>());
	return ofRunMainLoop();
}
