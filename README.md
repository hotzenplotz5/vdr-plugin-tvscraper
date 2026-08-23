# vdr-plugin-tvscraper

This is a "plugin" for the Video Disk Recorder (VDR).

- Written by:                   Stefan Braun <louis.braun@gmx.de>
- Re-written and maintained by: Markus Ehrnsperger (MarkusE @ vdr-portal.de)
- Latest version available at:  https://codeberg.org/MarkusE/vdr-plugin-tvscraper

Movie information provided by [TMDB](https://www.themoviedb.org/). "This product uses the TMDB API but is not endorsed or certified by TMDB."
Series / TV show information provided by TheTVDB.com. [Please consider supporting them](https://u10505776.ct.sendgrid.net/ls/click?upn=xMYYCP13hVd-2BZPpbVcMPHeLXfv-2BPRdIsKm2qSeirIHi7kH9am8IxD-2BavFbeqGqIXIcjH_INgc0CXRkIvGU-2BJ1W6HLAynNbR0UBoMb2tkpDdezO3QRj-2FQPQAMrtJKVcB0N7eSvbYpjQTDNOQBf2pb94uDgGr0-2BXyXFk7Oyfva30BASYCRLvtRQyi5eOCAbH8fon7UETlPydobeLA3Recu9OsXol8c7Ng4pDAsH6KsFF8CH7HQoVxivnpKrQW2v4ek7U-2BYlWmH31o9Koke3vq-2FDsQ0P-2BiKLECU3LgttsntUcN8fnUs-3D).

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
See the file COPYING for more information.

Description
-----------

TVScraper runs in the background and collects metadata (posters,
banners, fanart, actor thumbs and roles, descriptions) for all
available EPG events on selectable channels and for recordings.
Additionally the plugin provides the collected metadata via the VDR
service interface to other plugins which deal with EPG information.

TVScraper uses the thetvdb.com API for collecting series metadata and
themoviedb.org API for movies. Check the websites of both services for
the terms of use.

Important: To avoid unnecessary traffic, only activate these channels
to be scraped which are reasonable. After plugin installation all
channels are deactivated by default, so please consider this point when
you activate the channels you are interested in ;)

Additionally you are invited to contribute to the used web services with
providing missing data for your favorite movies and series.

Additional documentation is available in the
[wiki](https://codeberg.org/MarkusE/vdr-plugin-tvscraper/wiki)
and it's sub-pages.

It is also possible to enhance the EPG provided by stations with information
from external EPG providers.


Requirements
------------

- VDR 2.4.0 or later. Recommended: VDR 2.7.9 or later (VDR 2.7.9 introduced languages for EPG texts)
- libsqlite3   sqlite3 3.24.0 (2018-06-04) or later
- libcurl
- gcc v8 or later. gcc must support -std=c++17.
- linux 4.11, glibc 2.28 (for statx)

- libgumbo  (only for the example plugin). Package libgumbo-dev on debian.
  - Source: https://github.com/google/gumbo-parser/blob/master/original-README.md
- unzip (only for the example2 plugin)
- If you use TVGuide: Version 1.3.6+ is required
- If you use SkinNopacity: Version 1.1.15+ is required
- If you use skinFlatPlus: Version 0.6.7+ is required

Installation and configuration
------------------------------

Just install the plugin depending on your used distribution. During VDR
startup the plugin base directory can be set with the following option:

-d \<CACHEDIR\>, --dir=\<CACHEDIR\> Set directory where database and images
                                are stored

If no directory is provided, the plugin uses VDRCACHEDIR as default.
Please care about that the user who runs VDR has full read/write access
to this directory, otherwise the plugin will not start.

If a client can access this directory (because it is mounted), and the
parameter

--readOnlyClient

is provided, the client needs only read access, and will not scrape.
This feature is experimental, and might not work in all situations,
e.g. for very old recordings with missing data in the info/info.vdr file.
Make sure that the same version of tvscraper is running on client and server.
In some situations,
- sudo systemctl enable rpc-statd and
- sudo systemctl start rpc-statd
on the server might help

As already mentioned, after first installations no channels are activated
to be scraped. Please configure these channels in the plugin setup menu.
(not required in --readOnlyClient mode).

With a "make install" the file "override.conf" which provides the
possibility to define scraping behaviour manually (see description
below) is created in \<PLGCFGDIR\> (for debian based distributions,
this should be /var/lib/vdr/plugins/tvscraper).
An existing override.conf will not be overwritten.

The plugin uses a sqlite3 database to store the necessary information.
If /dev/shm/ is available, the database is kept in memory during runtime
which improves performance. In the configured plugin basedir only a
persistent backup of the database is stored then. If /dev/shm/ is not
available, only the database file in the plugin base directory is used.

Languages
---------

See doc/Languages.md

External EPG
------------
There are solutions to import external EPG to VDR, mixing the
EIT EPG information (coming from the station) with the information
of the external EPG provider, and using own IDs for the EPG events.
See, for example, [epgd](https://github.com/horchi/vdr-epg-daemon).
While this works good over all, it breaks VDR functions relying
on data from EIT, like VPS.

To ensure the complete VDR functionality relying on EIT (including VPS),
another approach can be used: Leave VDR as is in almost all aspects,
and only replace the description of the EPG events with information
from an external EPG provider.
For this, tvscraper has a plugin interface. These plugins can
add the description for events, from external EPG providers.

To enable this feature:
- Disable all other plugins providing external epg, like vdr-plugin-epg2vdr.
- Copy the channelmap.conf file in the format
defined by [epgd](https://github.com/horchi/vdr-epg-daemon) to \<PLGCFGDIR\>
- Note: even if the format of channelmap.conf is identical, this does not
mean that all [epgd](https://github.com/horchi/vdr-epg-daemon) features
are available.
- Install one or more plugins for external EPG providers (see below).
A plugin is required for each external EPG provider configured in channelmap.conf
- Restart VDR. That should be all.

The example plugin:
- As proof of concept, an example plugin comes with tvscraper.
It provides external EPG information from tvsp.
It also supports images, but only with a very slow download rate. Depending on the
number of Events the download of all images will take VERY long.
- Note: This example plugin is only a proof of concept and not intended for productive use.
It uses only information which is publicly available on the internet.
Make sure to use it only if this is allowed by the laws and
regulations applicable to you.
- Create the example plugin with "make plugins" in the tvscraper source directory
- Install the example plugin with "sudo make install-plugins" in the tvscraper source directory
- Restart VDR
- To disable this feature, remove channelmap.conf from \<PLGCFGDIR\>
directoy and restart VDR
- To write another plugin, for another external EPG provider: use the "example" plugin as template

Directories
-----------

The plugin uses the following directories:
- \<CACHEDIR\>: For the database tvscraper2.db
- \<CACHEDIR\>/movies: For images found in www.themoviedb.org
- \<CACHEDIR\>/series: For images found in thetvdb.com
- \<CACHEDIR\>/epg: For images from the external epg provider: if configured (see "External EPG"), and no other images are available
- \<CACHEDIR\>/recordings: For images from the external epg provider (in case they are used in recordings)

Usage
-----

After the initial configuration the plugin runs completely independent in
the background, you don't have to care about anything.

The plugins checks every 10 minutes for new EPG events and collects the metadata for
these events automatically.
Every 24 hours already existing EPG events are re-scanned, in case they
changed (same stations add the shorttext later on, and some stations
change event IDs ...).
All recordings known to VDR are regularly compared with the recordings in tvscrapers database.
If there is a VDR recording not yet in tvscrapers database, this recording is scraped
and added to tvscrapers database.
This ensures automatic scraping of new recordings created by this VDR, another VDR or
an external tool.
Such new recordings may be created by timers, cutting a recording, or any other means.

After each run the plugin performs a cleanup, all images for movies which
are not available in the current EPG or recordings are deleted. Actors thumbs
are kept to avoid unnecessary traffic for the web services, because the
probability that this data is needed in the future again is rather high.

Usage of override.conf
----------------------

Even if tvscraper tries to do everything correct on
it's own, in some cases scraping delivers wrong results.

You can use \<PLGCFGDIR\>/override.conf to adjust the scraping behaviour.

The syntax and features of this file are described in comments at the
beginning of this file, see conf/override.conf

Service Interface
-----------------

Other Plugins can request information about meta data from tvscraper via
a call to the provided service interface.

In general each call expects a pointer to a cEvent or cRecording
object as input variable inside the struct passed to the call.
Note:
- In case of a cEvent, call.recording must be nullptr.
- In case of a cRecording, call.event must be nullptr.


As output variables tvscraper provides media info via the "cTvMedia" struct:

```
class cTvMedia {
public:
    std::string path;
    int width;
    int height;
};
```

and actors information via the "cActor" struct:

```
class cActor {
    std::string name;
    std::string role;
    cTvMedia actorThumb;
};
```

Some calls offered by the service interface (see services.h for complete list):


- GetPoster

  Retreive poster for specified event or recording.

```
// Data structure for service "GetPoster"
class ScraperGetPoster {
public:
// in
    const cEvent *event;             // poster for this event
    const cRecording *recording;     // or for this recording
//out
    cTvMedia poster;
};
```

    Example:

```
    static cPlugin *pTVScraper = cPluginManager::GetPlugin("tvscraper");
    if (pTVScraper) {
      ScraperGetPoster call;
      call.event = Event;                 //provide event here
      call.recording = Recording;         //if recording, otherwise NULL
      if (pTVScraper->Service("GetPoster", &call)) {
          ... further processing of call.media
      }
    }
```

- call GetEventType, GetSeries & GetMovie

```
// Data structure for service "GetEventType"
class ScraperGetEventType {
public:
// in
    const cEvent *event;             // check type for this event
    const cRecording *recording;     // or for this recording
//out
    tvType type;                     // tSeries or tMovie or tNone
    int movieId;
    int seriesId;
    int episodeId;
};
```

Example: (see services.h for data structures of cSeries & cMovie, and for enum tvType with tSeries & tMovie)

```
  static cPlugin *pTVScraper = cPluginManager::GetPlugin("tvscraper");
  if (pTVScraper) {
    ScraperGetEventType call;
    call.event = Event;                 //if event, provide event here. Otherwise nullptr
    call.recording = Recording;         //if recording. Otherwise nullptr
    if (pTVScraper->Service("GetEventType", &call)) {
      if (call.type == tSeries) {
        cSeries call_series;
        call_series.seriesId = call.seriesId;
        call_series.episodeId = call.episodeId;
        if (pTVScraper->Service("GetSeries", &call_series)) {
        ... further processing ...
      } else if (call.type == tMovie) {
        cMovie call_movie;
        call_movie.movieId = call.movieId;
        if (pTVScraper->Service("GetMovie", &call_movie)) {
        ... further processing ...
      }
    }
```

See services.h for more available methods
