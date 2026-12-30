// Clockwise & family - Windows Phone / Windows 10 UWP host, code only (no XAML files).
// Uses the C++/WinRT headers that come with the Windows 10 SDK and hosts the web engine
// from www/ in a WebView.  Builds with any MSVC that supports C++17 and the Windows 10 SDK,
// even without the Visual Studio "Universal Windows Platform development" workload.
#include <windows.h>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>

using namespace winrt;
using namespace Windows::ApplicationModel::Activation;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;

namespace ClockwiseWP
{
    struct App : ApplicationT<App>
    {
        App() = default;

        void OnLaunched(LaunchActivatedEventArgs const&)
        {
            Window window = Window::Current();
            WebView web;
            web.Source(Windows::Foundation::Uri(L"ms-appx-web:///www/index.html"));
            window.Content(web);
            window.Activate();
        }
    };
}

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    Application::Start([](auto&&) { winrt::make<ClockwiseWP::App>(); });
    return 0;
}
