# How the Mac download looks when it is opened: the app on the left, Applications on the right, an arrow between them.
#   python3 -m dmgbuild -s tools/dmg_settings.py Clockwise Clockwise-macos-universal-intel-arm.dmg
# (dmgbuild writes the window's layout itself, so no Finder has to be running)
format = 'UDZO'
files = ['Clockwise.app']
symlinks = {'Applications': '/Applications'}
icon = 'res/clockwise.icns'
background = 'res/dmg-background.png'       # with dmg-background@2x.png for sharp screens
window_rect = ((200, 200), (600, 400))
default_view = 'icon-view'
show_toolbar = show_status_bar = show_sidebar = show_pathbar = show_tab_view = False
icon_size = 112
text_size = 13
icon_locations = {'Clockwise.app': (150, 190), 'Applications': (450, 190)}
