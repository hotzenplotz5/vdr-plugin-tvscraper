# Content:

Languages of EPG data sent by stations
--------------------------------------
Display language of tvscraper data
----------------------------------


# Languages of EPG data sent by stations
Stations send the language of EPG texts together with the EPG texts.
VDR supports these languages since version 2.7.9.
-> make sure to use VDR 2.7.9 or later, so the following features will work.

Out of historical reasons (prior to VDR 2.7.9), tvscraper allows to
maintain languages for each channel in the settings menu.
With VDR 2.7.9, this is not be needed any more in many cases.
It is still possible to use this menu, out of the following reasons:
- Users might still have older VDR versions
- It might be necessary to override the language, in case data from stations is missing or wrong
- For old recordings recorded prior to VDR 2.7.9, the language information is missing

In the tvscraper setup "Set language for each channel" languages can be:
- \<language name\>: User explicitly assigned this language to the channel. This language is used and language information from the station (if any) is ignored
- From EPG [\<language name\>]: For this channel, the station is sending this language which will be used.
- Default: Currently, for this channel there is no language from the station available.
  Possible reasons are:
  - VDR did not yet an EIT scan for this channel
  - The EIT scan for this channel is disabled
  - The station is sending no or nonstandard language information
  As soon as a language from the station becomes available, this language will be used.
  Otherwise, the display language will be used

At the end of the channel list, there is a section "Channels used only in recordings".
For these channels, the option "From EPG ..." is not available, as currently no station is sending EPG for this channel.
We do not save language information for channels.
But, for recordings created with VDR 2.7.9 or later, the language information is saved together with the recording in the info file.
This language will be used if you select "default" for this recordings channel.
If this channel is used for old (prior VDR 2.7.9) and new recordings, you should still explicitly maintain the language, to ensure the correct language for the old recordings.


# Display language of tvscraper data
The very first time VDR is started with tvscraper, tvscraper checks the operating system language.
This language becomes the display language.
This language is displayed in the setup ("System language"), but cannot be changed.
Even if the operating system language is changed later, the tvscraper "System language" still remains the same.

Reason: The data to be displayed is saved in database tables without any language information.
This is a historical design flaw.

To change the "System language":
- Stop VDR
- Edit VDR's setup.conf, delete the line "tvscraper.defaultLanguage = ..."
- Delete all tvscraper database tables like /dev/shm/tvscraper2.db and \<CACHEDIR\>/tvscraper2.db
  See README.md for definition of \<CACHEDIR\>. On debian like systems, this is normally /var/cache/vdr/plugins/tvscraper
- Delete all content downloaded by tvscraper. This is everything in \<CACHEDIR\>
- Change the operating system language to the desired tvscraper display language.
- Start VDR

Once you see the desired "System language" == display language in the setup menu, you can restart VDR to ensure that this is written to setup.conf.
After that, you can change the operating system language again. This will NOT change the tvscraper "System language".

And yes, I admit, this is too complicated. On the other hand side, it should only be necessary in exceptional cases, so no improvement is planned.

