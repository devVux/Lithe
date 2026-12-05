#pragma once

#include "EventDispatcher.hpp"

#include <GLFW/glfw3.h>
#include <IInput.hpp>

using namespace Lithe;

class MyInput: public IInput {
public:

	MyInput(EventDispatcher& dispatcher, GLFWwindow* w) : window(w) {
		dispatcher.on<MouseEvents::MouseWheelEvent>([this](MouseEvents::MouseWheelEvent e) {
			mScrollX = e.xoffset;
			mScrollY = e.yoffset;
			return false;
		});
	}

	void reset() {
		mScrollX = 0;
		mScrollY = 0;
	}

	[[nodiscard]] bool isKeyUp(Key code) const noexcept override {
		return glfwGetKey(window, static_cast<int>(code)) == GLFW_RELEASE;
	}

	[[nodiscard]] bool isKeyDown(Key code) const noexcept override {
		return glfwGetKey(window, static_cast<int>(code)) == GLFW_PRESS;
	}

	[[nodiscard]] bool isMouseUp(Button button) const noexcept override {
		return glfwGetMouseButton(window, static_cast<int>(button)) == GLFW_RELEASE;
	}

	[[nodiscard]] bool isMouseDown(Button button) const noexcept override {
		return glfwGetMouseButton(window, static_cast<int>(button)) == GLFW_PRESS;
	}

	[[nodiscard]] MousePos position() const noexcept override {
		double x, y;
		glfwGetCursorPos(window, &x, &y);
		return {static_cast<uint32_t>(x), static_cast<uint32_t>(y)};
	}

	[[nodiscard]] int xoffset() const noexcept override { return mScrollX; }

	[[nodiscard]] int yoffset() const noexcept override { return mScrollY; }

private:

	GLFWwindow* window;
	int			mScrollX {0};
	int			mScrollY {0};
};
