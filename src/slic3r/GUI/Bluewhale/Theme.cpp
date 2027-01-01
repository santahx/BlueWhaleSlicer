#include "Theme.hpp"

#ifdef __WXGTK__
#include <gtk/gtk.h>
#endif

namespace Slic3r { namespace GUI { namespace Bluewhale {

ColorRGBA canvas_top() { return {0.227f, 0.318f, 0.408f, 1.0f}; }

void apply_native_theme()
{
#if defined(__WXGTK__) && GTK_CHECK_VERSION(3, 20, 0)
    static const char *css = R"(
        window, dialog, .background { background-color: #0B2A4E; color: #FFFFFF; }
        menu, .menu, .context-menu, popover, popover.background { background-color: #0F3B69; color: #FFFFFF; border: 1px solid #153860; border-radius: 8px; padding: 4px; }
        menuitem { color: #FFFFFF; border-radius: 6px; padding: 4px 8px; }
        menuitem:hover, modelbutton:hover { background-color: #1F7FD9; color: #FFFFFF; }
        menuitem:disabled, menuitem:disabled label { color: #6F95BF; }
        menu separator, separator { background-color: #1C5C9C; }
        menuitem check, menuitem radio { color: #27D3E8; }
        tooltip, tooltip.background { background-color: #124072; color: #FFFFFF; border: 1px solid #153860; border-radius: 7px; }
        tooltip label { color: #FFFFFF; }
        scrollbar, scrollbar trough { background-color: #0B2A4E; border-color: #0B2A4E; }
        scrollbar slider { background-color: #2A6BB0; border-radius: 8px; }
        scrollbar slider:hover, scrollbar slider:active { background-color: #27D3E8; }
        entry, textview, textview text { background-color: #071E3A; color: #FFFFFF; caret-color: #27D3E8; }
        entry { border-color: #153860; }
        entry selection, textview text selection, label selection { background-color: #1F7FD9; color: #FFFFFF; }
        treeview.view { background-color: #0B2A4E; color: #FFFFFF; border-color: #153860; }
        treeview.view:selected { background-color: #1F7FD9; color: #FFFFFF; }
        treeview.view header button { background-color: #124072; color: #FFFFFF; border-color: #153860; }
        button { background-image: none; background-color: #17497E; color: #FFFFFF; border-color: #153860; border-radius: 8px; text-shadow: none; }
        button:hover { background-color: #2470B8; }
        button:checked, button:active, button.suggested-action { background-color: #1F7FD9; }
        check, radio { background-image: none; background-color: #071E3A; border-color: #3D9BE9; color: #071E3A; }
        check:checked, radio:checked { background-color: #27D3E8; border-color: #27D3E8; color: #071E3A; }
        progressbar trough, scale trough { background-color: #071E3A; }
        progressbar progress, scale highlight { background-image: none; background-color: #27D3E8; }
        filechooser box, filechooser stack, filechooser paned, filechooser actionbar, filechooser scrolledwindow, filechooser revealer,
        placessidebar, placessidebar list, placessidebar viewport, .sidebar { background-image: none; background-color: #0B2A4E; color: #FFFFFF; }
        placessidebar row { background-color: transparent; color: #FFFFFF; }
        placessidebar row:hover { background-color: #124072; }
        placessidebar row:selected { background-color: #1F7FD9; }
        headerbar { background-image: none; background-color: #071E3A; color: #FFFFFF; border-color: #071E3A; }
    )";
    GdkScreen *screen = gdk_screen_get_default();
    if (screen == nullptr)
        return;
    g_object_set(gtk_settings_get_for_screen(screen), "gtk-application-prefer-dark-theme", TRUE, nullptr);
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, css, -1, nullptr);
    // Above the desktop theme, below the colours wxWidgets sets on single windows.
    gtk_style_context_add_provider_for_screen(screen, GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_SETTINGS + 50);
    g_object_unref(provider);
#endif
}

void settle_layout()
{
#ifdef __WXGTK__
    for (int i = 0; i < 500 && gtk_events_pending(); ++i)
        gtk_main_iteration_do(FALSE);
#endif
}

void dim_icon_pixel(const unsigned char *rgb, unsigned char *out)
{
    static constexpr int deep[3] = {20, 62, 106}, shallow[3] = {92, 136, 184};
    const int light = (rgb[0] * 30 + rgb[1] * 59 + rgb[2] * 11) / 100;
    for (int i = 0; i < 3; ++i)
        out[i] = static_cast<unsigned char>(deep[i] + (shallow[i] - deep[i]) * light / 255);
}

}}} // namespace Slic3r::GUI::Bluewhale
