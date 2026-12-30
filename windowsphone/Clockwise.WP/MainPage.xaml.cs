using System;
using Windows.UI.Core;
using Windows.UI.Xaml;
using Windows.UI.Xaml.Controls;
using Windows.UI.Xaml.Navigation;

namespace ClockwiseWP
{
    public sealed partial class MainPage : Page
    {
        public MainPage()
        {
            InitializeComponent();
            Loaded += OnLoaded;
            Unloaded += OnUnloaded;
        }

        private void OnLoaded(object sender, RoutedEventArgs e)
        {
            // The phone Start screen host page and the engine live in the package under www/.
            PetView.Navigate(new Uri("ms-appx-web:///www/index.html"));
            SystemNavigationManager.GetForCurrentView().BackRequested += OnBackRequested;
        }

        private void OnUnloaded(object sender, RoutedEventArgs e)
        {
            SystemNavigationManager.GetForCurrentView().BackRequested -= OnBackRequested;
        }

        private async void OnBackRequested(object sender, BackRequestedEventArgs e)
        {
            // Close Settings and characters (or a friend menu) before the Back button leaves the app.
            try
            {
                string result = await PetView.InvokeScriptAsync("eval", new[]
                {
                    "(function(){var had=!!document.querySelector('iframe[title=\"Clockwise settings\"]');" +
                    "if(window.cwCloseMenu)window.cwCloseMenu();" +
                    "try{window.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}));}catch(err){}" +
                    "return had?'1':'0';})()"
                });
                if (result == "1")
                {
                    e.Handled = true;
                }
            }
            catch (Exception)
            {
                // The page may not be loaded yet: let the system handle Back.
            }
        }
    }
}
