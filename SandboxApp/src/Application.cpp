#include "edpch.h"
#include "Application.h"

Application::Application() 
{
	isRunning = true;
}

Application::~Application() {

}

void Application::Run()
{
	unsigned int frameCnt = 0;
	while (isRunning)
	{
		frameCnt++;
		if (frameCnt == 10)
		{
			std::cout << "Sending synchronous events to the Application instance" << std::endl;
			MouseMovedEvent e(100, 200);
			OnEvent(e);

			KeyPressedEvent e2(65);
			OnEvent(e2);
		}
		if (frameCnt == 20)
		{
			std::cout << "Sending synchronous and deferred events to the Application instance" << std::endl;
			eventQueue.QueueEvent<MouseScrolledEvent>(10, 20, true);

			MouseMovedEvent e(300, 400);
			OnEvent(e);

			MouseButtonClickedEvent e2 (1, 2, 3);
			OnEvent(e2);

			eventQueue.QueueEvent<WindowClosedEvent>();
		}

		eventQueue.ExecuteQueuedEvents([this](Event& e) {
			OnEvent(e);
		});
	}

}

void Application::OnEvent(Event& e)
{
	EventDispatcher dispatcher(e);

	// We bind the function address, the 'this' instance, and a placeholder for the event argument
	dispatcher.DispatchEvent<WindowClosedEvent>([this](auto& e) { return OnWindowClosed(e); });
	dispatcher.DispatchEvent<WindowResizedEvent>([this](auto& e) { return OnWindowResized(e); });
	dispatcher.DispatchEvent<MouseMovedEvent>([this](auto& e) { return OnMouseMoved(e); });
	dispatcher.DispatchEvent<MouseButtonClickedEvent>([this](auto& e) { return OnMouseClicked(e); });
	dispatcher.DispatchEvent<MouseButtonPressedEvent>([this](auto& e) { return OnMousePressed(e); });
	dispatcher.DispatchEvent<MouseButtonReleasedEvent>([this](auto& e) { return OnMouseReleased(e); });
	dispatcher.DispatchEvent<MouseScrolledEvent>([this](auto& e) { return OnMouseScrolled(e); });
	dispatcher.DispatchEvent<KeyPressedEvent>([this](auto& e) { return OnKeyPressed(e); });
	dispatcher.DispatchEvent<KeyReleasedEvent>([this](auto& e) { return OnKeyReleased(e); });
}

bool Application::OnWindowClosed(WindowClosedEvent& e)
{
	isRunning = false;
	std::cout << "Window closed event received. Stopping the application." << std::endl;

	return true;
}

bool Application::OnWindowResized(WindowResizedEvent& e)
{
	std::cout << "Window resized to: " << e.GetWidth() << "x" << e.GetHeight() << std::endl;
	return true;
}

bool Application::OnMouseMoved(MouseMovedEvent& e)
{
	std::cout << "Mouse moved to: " << e.GetPosX() << ", " << e.GetPosY() << std::endl;
	return true;
}

bool Application::OnMouseClicked(MouseButtonClickedEvent& e)
{
	std::cout << "Mouse button clicked: " << e.GetButtonID() << std::endl;
	return true;
}

bool Application::OnMousePressed(MouseButtonPressedEvent& e)
{
	std::cout << "Mouse button pressed: " << e.GetButtonID() << std::endl;
	return true;
}

bool Application::OnMouseReleased(MouseButtonReleasedEvent& e)
{
	std::cout << "Mouse button released: " << e.GetButtonID() << std::endl;
	return true;
}

bool Application::OnMouseScrolled(MouseScrolledEvent& e)
{
	std::cout << "Mouse scrolled at: " << e.GetPosX() << ", " << e.GetPosY() << " Scroll Up: " << (e.GetIsScrollUp() ? "Yes" : "No") << std::endl;
	return true;
}

bool Application::OnKeyPressed(KeyPressedEvent& e)
{
	std::cout << "Key pressed: " << e.GetKeyCode() << std::endl;
	return true;
}

bool Application::OnKeyReleased(KeyReleasedEvent& e)
{
	std::cout << "Key released: " << e.GetKeyCode() << std::endl;
	return true;
}

int main(int argc, char** argv)
{
	Application app;
	app.Run();
}