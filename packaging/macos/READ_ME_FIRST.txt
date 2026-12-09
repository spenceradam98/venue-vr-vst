VENUE VR - macOS install
========================

1. Right-click (or Control-click) "Install Venue VR.pkg" and choose Open.
   macOS will warn that it is from an unidentified developer: the plugin is not signed or
   notarised by Apple. Click Open to continue.
   If macOS only offers "Move to Bin" / "Done": open System Settings > Privacy & Security,
   scroll down to the message about "Install Venue VR.pkg" and click "Open Anyway".

2. Follow the installer. It puts:
     Venue VR.vst3       in /Library/Audio/Plug-Ins/VST3
     Venue VR.component  in /Library/Audio/Plug-Ins/Components   (Audio Unit: Logic, GarageBand, Ableton...)
     Venue VR.app        in /Applications                         (standalone, no DAW needed)

3. Restart your DAW and rescan plugins. Venue VR is an effect: put it LAST on your master track.
   It is for listening only - bypass it before you export.

If your DAW refuses to load it, or the app says it is damaged, clear the download quarantine in
Terminal and rescan:
   sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Venue VR.vst3" "/Library/Audio/Plug-Ins/Components/Venue VR.component" "/Applications/Venue VR.app"

Logic Pro: if Venue VR doesn't show up, run this in Terminal, then reopen Logic:
   killall -9 AudioComponentRegistrar

Strobes and blinders flash. Switch Strobes off (Strobes & Drops page) if flashing lights affect you.

To uninstall, delete the three files listed in step 2.
