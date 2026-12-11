#ifndef __TVSCRAPER_CONTENT_CATEGORIES_H
#define __TVSCRAPER_CONTENT_CATEGORIES_H
#include <string>
#include <vector>
#include <map>
#include <vdr/thread.h>
#include "tools/tvscraperhelpers.h"
/*
 *
 *  See DVB-SI spec (ETSI EN 300 468 V1.11.1 (2010-04), page 40 at
 *  <https://www.etsi.org/deliver/etsi_en/300400_300499/300468/01.11.01_60/en_300468v011101p.pdf>
 *
 *  for TheMovieDb, see https://developer.themoviedb.org/reference/genre-movie-list
 *                  and https://developer.themoviedb.org/reference/genre-tv-list
 * */

class cContent_category {
  public:
    uchar Content() const { return m_content; }
    int Themoviedb_movie() const { return m_themoviedb_movie; }
    int Themoviedb_tv() const { return m_themoviedb_tv; }
    int Thetvdb() const { return m_Thetvdb; }
    friend class cContent_categories
  private:
    uchar m_content; // this is the Content_nibble as defined in ETSI EN 300 468 V1.11.1 (2010-04), page 40
    int m_themoviedb_movie;  // https://api.themoviedb.org/3/genre/movie/list
    int m_themoviedb_tv;     // https://api.themoviedb.org/3/genre/tv/list
    int m_thetvdb;           // https://thetvdb.com/genres
};

bool operator< (const cLanguage &l1, const cLanguage &l2) { return l1.Id() < l2.Id(); }
bool operator< (int l1, const cLanguage &l2) { return l1 < l2.Id(); }
bool operator< (const cLanguage &l1, int l2) { return l1.Id() < l2; }
bool operator== (const cLanguage &l1, const cLanguage &l2) { return l1.Id() == l2.Id(); }

struct gt_iso {
  bool operator ()(const cLanguage *l1, const cLanguage *l2) const {
    int ie = memcmp(l1->Iso(), l2->Iso(), 4);
    return ie?ie>0:l1->Prio() > l2->Prio();
  }
  bool operator ()(const cLanguage *l1, const char *iso) const {
    return memcmp(l1->Iso(), iso, 4) > 0;
  }
  bool operator ()(const char *iso, const cLanguage *l2) const {
    return memcmp(iso, l2->Iso(), 4) > 0;
  }
};
struct gt_thetvdb {
  bool operator ()(const cLanguage *l1, const cLanguage *l2) const {
    int ie = strcmp(l1->Thetvdb(), l2->Thetvdb() );
    return ie?ie>0:l1->Prio() > l2->Prio();
  }
  bool operator ()(const cLanguage *l1, const char *thetvdb) const {
    return strcmp(l1->Thetvdb(), thetvdb) > 0;
  }
  bool operator ()(const char *thetvdb, const cLanguage *l2) const {
    return strcmp(thetvdb, l2->Thetvdb() ) > 0;
  }
};
struct gt_themoviedb {
  bool operator ()(const cLanguage *l1, const cLanguage *l2) const {
    int ie = strcmp(l1->Themoviedb(), l2->Themoviedb() );
    return ie?ie>0:l1->Prio() > l2->Prio();
  }
  bool operator ()(const cLanguage *l1, const char *themoviedb) const {
    return strcmp(l1->Themoviedb(), themoviedb) > 0;
  }
  bool operator ()(const char *themoviedb, const cLanguage *l2) const {
    return strcmp(themoviedb, l2->Themoviedb() ) > 0;
  }
};

class cContent_categories {
  public:
// get language
    const cLanguage *GetLanguage(const cRecording *recording) const;
template<class E>
    const cLanguage *GetLanguage(const E *event) const;

// search m_languages (list of all supported languages)
    const cLanguage *GetLanguage(int l) const;
    const cLanguage *GetLanguageIso(const char *iso) const;
    const cLanguage *GetLanguageThetvdb(const char *thetvdb, const char *context = nullptr) const;
    const cLanguage *GetLanguageThemoviedb(const char *themoviedb) const;

  private:
// list of data that can be changed in the setup menu
// we make these private, as access from several threads is possible. The methods to access the lists provide proper protection
    std::vector<int> m_AdditionalLanguages;
    std::map<tChannelID, int> m_setup_channel_language; // this is the map saved in setup.conf. If a channel is not in this map, it has the default language
// End of list of data that can be changed in the setup menu

    cSortedVector<cLanguage*, gt_iso> m_languages_iso;
    cSortedVector<cLanguage*, gt_thetvdb> m_languages_thetvdb;
    cSortedVector<cLanguage*, gt_themoviedb> m_languages_themoviedb;


    const cLanguage *GetLanguageFromEPG_int(const cChannel *Channel, unsigned max_epg_entries = std::numeric_limits<unsigned>::max()) const;
    const cLanguage *GetLanguage_int(int l) const;
///< if l is not in the list, write error to syslog and return nullptr
///< if l is duplicate language: return pointer to nun-duplicate language

  public:
    cContent_categories() {
      m_languages_iso.reserve(m_languages.size() );
      m_languages_thetvdb.reserve(m_languages.size() );
      m_languages_themoviedb.reserve(m_languages.size() );
      m_max_name_length = 0;
      m_max_id = 0;
      for (const cLanguage &l: m_languages) {
        m_languages_iso.insert((cLanguage *)&l);
        m_languages_thetvdb.insert((cLanguage *)&l);
        m_languages_themoviedb.insert((cLanguage *)&l);
        m_max_name_length = std::max(m_max_name_length, strlen(l.m_name));
        m_max_id = std::max(m_max_id, l.Id());
      }
      Update_channel_station_language();
    }
    ~cLanguages() {}
    void Initialize() { if (m_defaultLanguage == &m_emergencyLanguage) setDefaultLanguage(); }
    void Update_channel_station_language();

    const std::vector<cContent_category> m_content_categories =
{
{ 0x10,    18,    18, 12}, // drama
{ 0x11,    80,    80, 14}, // detective  -> crime
{ 0x11,    53,     0, 24}, // thriller
{ 0x11,     0,     0, 22}, // thriller -> suspense
{ 0x12,    12, 10759, 18}, // adventure
{ 0x12,    37,    37, 26}, // western
{ 0x12, 10752,     0, 34}, // war
{ 0x13,   878, 10765,  2}, // science fiction
{ 0x13,    14, 10765, 10}, // fantasy
{ 0x13,    27,     0,  6}, // horror
{ 0x14,    35,    35, 15}, // comedy
{ 0x15,     0, 10766,  1}, // soap
{ 0x15,     0,     0,  0}, // melodrama
{ 0x15,     0,     0,  0}, // folkloric
{ 0x16, 10749,     0, 28}, // romance
{ 0x17,    36,     0, 33}, // historical movie/drama  (skip serious/classical/religious movie/drama, no match)
{ 0x18,     0,     0,  0}, // adult movie/drama
{ 0x1F,    28, 10759, 19}, // user defined -> action
{ 0x20,     0, 10763,  4}, // news/current affairs (general)
{ 0x21,     0,     0,  0}, // news/weather report
{ 0x22,     0,     0,  0}, // news magazine
{ 0x23,    99,    99, 13}, // documentary (regarding news/current affairs)
{ 0x24,     0,     0,  0}, // discussion/interview/debate
{ 0x30,     0,     0, 36}, // show/game show (general)
{ 0x31,     0,     0,  8}, // game show/quiz/contest
{ 0x32,     0,     0,  0}, // variety show
{ 0x33,     0, 10767, 23}, // talk show
{ 0x40,     0,     0, 21}, // sports (general)
{ 0x50, 10751, 10751, 11}, // children's/youth programmes (general) -> family
{ 0x50,     0, 10762, 16}, // children's/youth programmes (general) -> children, kids
{ 0x55,    16,    16, 17}, // cartoons/puppets (for children). We match cartoons to animation (best option?)
{ 0x55,     0,     0, 27}, // cartoons/puppets (for children). -> anime
{ 0x60, 10402,     0,  0}, // music/ballet/dance (general)
{ 0x65,     0,     0, 29}, // musical/opera
{ 0x80,     0,     0,  0}, // social/political issues/economics (general)
{ 0x81,     0,     0,  0}, // magazines/reports/documentary  (regarding social/political issues/economics)
{ 0xA1,     0,     0, 25}, // tourism/travel
{ 0xA5,     0,     0,  9}, // cooking -> food
{ 0xA7,     0,     0,  7}, // gardening
};
/*
 * Mystery: missing :(
 *
 *  See DVB-SI spec (ETSI EN 300 468 V1.11.1 (2010-04), page 40 at
 *  <https://www.etsi.org/deliver/etsi_en/300400_300499/300468/01.11.01_60/en_300468v011101p.pdf>
 *
content_nibble_level_1: This 4-bit field represents the first level of a content identifier. This field shall be coded
according to table 28.
content_nibble_level_2: This 4-bit field represents the second level of a content identifier. This field shall be coded
according to table 28

Table 28: Content_nibble level 1 and 2 assignments
Content_nibble_level_1 Content_nibble_level_2 Description
0x0 0x0 to 0xF undefined content
        Movie/Drama:
0x1 0x0 movie/drama (general)
0x1 0x1 detective/thriller
0x1 0x2 adventure/western/war
0x1 0x3 science fiction/fantasy/horror
0x1 0x4 comedy
0x1 0x5 soap/melodrama/folkloric
0x1 0x6 romance
0x1 0x7 serious/classical/religious/historical movie/drama
0x1 0x8 adult movie/drama
0x1 0x9 to 0xE reserved for future use
0x1 0xF user defined
        News/Current affairs:
0x2 0x0 news/current affairs (general)
0x2 0x1 news/weather report
0x2 0x2 news magazine
0x2 0x3 documentary
0x2 0x4 discussion/interview/debate
0x2 0x5 to 0xE reserved for future use
0x2 0xF user defined
        Show/Game show:
0x3 0x0 show/game show (general)
0x3 0x1 game show/quiz/contest
0x3 0x2 variety show
0x3 0x3 talk show
0x3 0x4 to 0xE reserved for future use
0x3 0xF user defined
        Sports:
0x4 0x0 sports (general)
0x4 0x1 special events (Olympic Games, World Cup, etc.)
0x4 0x2 sports magazines
0x4 0x3 football/soccer
0x4 0x4 tennis/squash
0x4 0x5 team sports (excluding football)
0x4 0x6 athletics
0x4 0x7 motor sport
0x4 0x8 water sport
0x4 0x9 winter sports
0x4 0xA equestrian
0x4 0xB martial sports
0x4 0xC to 0xE reserved for future use
0x4 0xF user defined
        Children's/Youth programmes:
0x5 0x0 children's/youth programmes (general)
0x5 0x1 pre-school children's programmes
0x5 0x2 entertainment programmes for 6 to14
0x5 0x3 entertainment programmes for 10 to 16
0x5 0x4 informational/educational/school programmes
0x5 0x5 cartoons/puppets
0x5 0x6 to 0xE reserved for future use
0x5 0xF user defined
        Music/Ballet/Dance:
0x6 0x0 music/ballet/dance (general)
0x6 0x1 rock/pop
0x6 0x2 serious music/classical music
0x6 0x3 folk/traditional music
0x6 0x4 jazz
0x6 0x5 musical/opera
0x6 0x6 ballet
0x6 0x7 to 0xE reserved for future use
0x6 0xF user defined
        Arts/Culture (without music):
0x7 0x0 arts/culture (without music, general)
0x7 0x1 performing arts
0x7 0x2 fine arts
0x7 0x3 religion
0x7 0x4 popular culture/traditional arts
0x7 0x5 literature
0x7 0x6 film/cinema
0x7 0x7 experimental film/video
0x7 0x8 broadcasting/press
0x7 0x9 new media
0x7 0xA arts/culture magazines
0x7 0xB fashion
0x7 0xC to 0xE reserved for future use
0x7 0xF user defined
        Social/Political issues/Economics:
0x8 0x0 social/political issues/economics (general)
0x8 0x1 magazines/reports/documentary
0x8 0x2 economics/social advisory
0x8 0x3 remarkable people
0x8 0x4 to 0xE reserved for future use
0x8 0xF user defined
        Education/Science/Factual topics:
0x9 0x0 education/science/factual topics (general)
0x9 0x1 nature/animals/environment
0x9 0x2 technology/natural sciences
0x9 0x3 medicine/physiology/psychology
0x9 0x4 foreign countries/expeditions
0x9 0x5 social/spiritual sciences
0x9 0x6 further education
0x9 0x7 languages
0x9 0x8 to 0xE reserved for future use
0x9 0xF user defined
        Leisure hobbies:
0xA 0x0 leisure hobbies (general)
0xA 0x1 tourism/travel
0xA 0x2 handicraft
0xA 0x3 motoring
0xA 0x4 fitness and health
0xA 0x5 cooking
0xA 0x6 advertisement/shopping
0xA 0x7 gardening
0xA 0x8 to 0xE reserved for future use
0xA 0xF user defined
        Special characteristics:
0xB 0x0 original language
0xB 0x1 black and white
0xB 0x2 unpublished
0xB 0x3 live broadcast
0xB 0x4 to 0xE reserved for future use
0xB 0xF user defined
0xC to 0xE 0x0 to 0xF reserved for future use
0xF 0x0 to 0xF user defined
 */

https://api.themoviedb.org/3/genre/movie/list
{
  "genres": [
    {
      "id": 28,  // tv 10759   -> 0x1F
      "name": "Action"
    },
    {
      "id": 12,  // tv 10759   -> 0x1 0x2
      "name": "Adventure"
    },
    {
      "id": 16,  // auch tv    -> 0x5 0x5
      "name": "Animation"
    },
    {
      "id": 35,  // auch tv    -> 0x1 0x4
      "name": "Comedy"
    },
    {
      "id": 80,  // auch tv    -> 0x1 0x1
      "name": "Crime"
    },
    {
      "id": 99,  // auch tv    -> 0x2 0x3 and -> 0x8 0x1
      "name": "Documentary"
    },
    {
      "id": 18,  // auch tv    -> 0x10
      "name": "Drama"
    },
    {
      "id": 10751,  // auch tv -> 0x50
      "name": "Family"
    },
    {
      "id": 14,  // tv 10765   -> 0x13
      "name": "Fantasy"
    },
    {
      "id": 36,  // no tv      -> 0x17
      "name": "History"
    },
    {
      "id": 27,  // no tv      -> 0x1 0x3
      "name": "Horror"
    },
    {
      "id": 10402,  // no tv   -> 0x6 0x0
      "name": "Music"
    },
    {
      "id": 9648,  // auch tv
      "name": "Mystery"
    },
    {
      "id": 10749,  // no tv  -> 0x16
      "name": "Romance"
    },
    {
      "id": 878,  // tv 10765  -> 0x1 0x3
      "name": "Science Fiction"
    },
    {
      "id": 10770,  // no tv  (ignore. Nowhere else)
      "name": "TV Movie"
    },
    {
      "id": 53,  // no tv   -> 0x1 0x1
      "name": "Thriller"
    },
    {
      "id": 10752,  // -> 0x1 0x2
      "name": "War"
    },
    {
      "id": 37,  // auch tv  -> 0x1 0x2
      "name": "Western"
    }
  ]
}
https://api.themoviedb.org/3/genre/tv/list
{
  "genres": [
    {
      "id": 10759,  // movie 28 & 12  -> 0x1F (Action)  -> 0x1 0x2 (Adventure)
      "name": "Action & Adventure"
    },
    {
      "id": 16,  // auch movie  -> 0x5 0x5
      "name": "Animation"
    },
    {
      "id": 35,  // auch movie -> 0x1 0x4
      "name": "Comedy"
    },
    {
      "id": 80,  // auch movie -> 0x1 0x1
      "name": "Crime"
    },
    {
      "id": 99,  // auch movie  -> 0x2 0x3 and -> 0x8 0x1
      "name": "Documentary"
    },
    {
      "id": 18,  // auch movie -> 0x10
      "name": "Drama"
    },
    {
      "id": 10751,  // auch movie -> 0x50
      "name": "Family"
    },
    {
      "id": 10762,  // no movie  -> 0x5 0x0
      "name": "Kids"
    },
    {
      "id": 9648,  // auch movie
      "name": "Mystery"
    },
    {
      "id": 10763,  // no movie  -> 0x2 0x0
      "name": "News"
    },
    {
      "id": 10764,  // no movie ? 0x2 0x3 documentary ?
      "name": "Reality"
    },
    {
      "id": 10765,  // movie 878 & 14  -> 0x13 (science fiction) -> 0x13 (Fantasy)
      "name": "Sci-Fi & Fantasy"
    },
    {
      "id": 10766,  // no movie  -> 0x1 0x5
      "name": "Soap"
    },
    {
      "id": 10767,  // no movie  -> 0x33
      "name": "Talk"
    },
    {
      "id": 10768,  // no movie  -> 0x80 (politics)
      "name": "War & Politics"   // we assume that this is documentation about current wars, and not a war movie ...
    },
    {
      "id": 37,  // auch movie  -> 0x1 0x2
      "name": "Western"
    }
  ]
}
Thetvdb:
https://api4.thetvdb.com/v4/genres
{
  "data": [
    {
      "id": 1,  -> 0x1 0x5
      "name": "Soap",
      "slug": "soap"
    },
    {
      "id": 2,  -> 0x1 0x3
      "name": "Science Fiction",
      "slug": "science-fiction"
    },
    {
      "id": 3,
      "name": "Reality",
      "slug": "reality"
    },
    {
      "id": 4,  -> 0x2 0x0
      "name": "News",
      "slug": "news"
    },
    {
      "id": 5,
      "name": "Mini-Series",
      "slug": "mini-series"
    },
    {
      "id": 6,  -> 0x1 0x3
      "name": "Horror",
      "slug": "horror"
    },
    {
      "id": 7, 0xA 0x7
      "name": "Home and Garden",
      "slug": "home-and-garden"
    },
    {
      "id": 8,  -> 0x31
      "name": "Game Show",
      "slug": "game-show"
    },
    {
      "id": 9,   -> 0xA 0x5
      "name": "Food",
      "slug": "food"
    },
    {
      "id": 10, -> 0x13
      "name": "Fantasy",
      "slug": "fantasy"
    },
    {
      "id": 11, -> 0x50
      "name": "Family",
      "slug": "family"
    },
    {
      "id": 12, -> 0x10
      "name": "Drama",
      "slug": "drama"
    },
    {
      "id": 13,  -> 0x2 0x3 and -> 0x8 0x1
      "name": "Documentary",
      "slug": "documentary"
    },
    {
      "id": 14,  -> 0x1 0x1
      "name": "Crime",
      "slug": "crime"
    },
    {
      "id": 15,  -> 0x1 0x4
      "name": "Comedy",
      "slug": "comedy"
    },
    {
      "id": 16,  -> 0x5 0x0
      "name": "Children",
      "slug": "children"
    },
    {
      "id": 17,  -> 0x5 0x5
      "name": "Animation",
      "slug": "animation"
    },
    {
      "id": 18,  -> 0x1 0x2
      "name": "Adventure",
      "slug": "adventure"
    },
    {
      "id": 19,  -> 0x1F
      "name": "Action",
      "slug": "action"
    },
    {
      "id": 21, -> 0x4 0x0
      "name": "Sport",
      "slug": "sport"
    },
    {
      "id": 22,  -> 0x1 0x1
      "name": "Suspense",
      "slug": "suspense"
    },
    {
      "id": 23,  -> 0x33
      "name": "Talk Show",
      "slug": "talk-show"
    },
    {
      "id": 24, -> 0x1 0x1
      "name": "Thriller",
      "slug": "thriller"
    },
    {
      "id": 25, -> 0xA 0x1
      "name": "Travel",
      "slug": "travel"
    },
    {
      "id": 26,  -> 0x1 0x2
      "name": "Western",
      "slug": "western"
    },
    {
      "id": 27,   // in Japan produzierte Zeichentrickfilme und Zeichentrickserien  -> cartoon -> 0x55
      "name": "Anime",
      "slug": "anime"
    },
    {
      "id": 28, -> 0x16
      "name": "Romance",
      "slug": "romance"
    },
    {
      "id": 29,   -> 0x6 0x5
      "name": "Musical",
      "slug": "musical"
    },
    {
      "id": 30,
      "name": "Podcast",
      "slug": "podcast"
    },
    {
      "id": 31,
      "name": "Mystery",
      "slug": "mystery"
    },
    {
      "id": 32,  // Independent film, a film produced outside of the major film studios
      "name": "Indie",
      "slug": "indie"
    },
    {
      "id": 33,  -> 0x17 (historical movie)
      "name": "History",
      "slug": "history"
    },
    {
      "id": 34,  -> 0x1 0x2
      "name": "War",
      "slug": "war"
    },
    {
      "id": 35,  Martial arts are codified systems and traditions of combat
      "name": "Martial Arts",
      "slug": "martial-arts"
    },
    {
      "id": 36,  -> 0x3 0x0
      "name": "Awards Show",
      "slug": "awards-show"
    }
  ]
}


*/
};

// implement class cLanguagesLock *************************
inline cLanguagesLock::cLanguagesLock(const cLanguages *languages, bool Write) {
#if !defined test_stringhelpers
  languages->stateLock.Lock(m_stateKey, Write);
#endif
}

// implement class cLanguages  ****************************

// get methods for languages
inline const cLanguage *cLanguages::GetLanguageIso(const char *iso) const {
// return nullptr if there is no language with this iso code.
// otherwise, return matching language with highet Prio()
  if (!iso || strlen(iso) != 3) return nullptr;
  auto f = m_languages_iso.find(iso);
  if (f == m_languages_iso.end() ) return nullptr;
  return *f;
}
inline const cLanguage *cLanguages::GetLanguageThetvdb(const char *thetvdb, const char *context) const {
// return nullptr if there is no language with this thetvdb code.
// otherwise, return matching language with highet Prio()
  if (!thetvdb || !*thetvdb) {
    if (context) esyslog3("no language provided, context ", context);
    return nullptr;
  }
  auto f = m_languages_thetvdb.find(thetvdb);
  if (f == m_languages_thetvdb.end() ) {
    if (context) esyslog3("language ", thetvdb, " in m_languages missing, context ", context);
    return nullptr;
  }
  return *f;
}
inline const cLanguage *cLanguages::GetLanguageThemoviedb(const char *themoviedb) const {
// return nullptr if there is no language with this themoviedb code.
// otherwise, return matching language with highet Prio()
  if (!themoviedb || !*themoviedb) return nullptr;
  auto f = m_languages_themoviedb.find(themoviedb);
  if (f == m_languages_themoviedb.end() ) return nullptr;
  return *f;
}
inline const cLanguage *cLanguages::GetLanguage_int(int l) const
// if l is not in the list, write error to syslog and return nullptr
// if l is duplicate language: return pointer to nun-duplicate language
{
  auto lIt = m_languages.find(l);
  if (lIt == m_languages.end() ) {
    esyslog3("Language number ", l, " not found, m_languages.size() = ", m_languages.size());
    return nullptr;
  }
  if (lIt->Prio() < 0) {
    auto lIt_nd = m_languages.find(-lIt->Prio());
    if (lIt_nd == m_languages.end() )
      esyslog3("Language number ", l, " nun-duplicate language ", -lIt->Prio(), " not found");
    else
      lIt = lIt_nd;
  }
  return &(*lIt);
}
inline const cLanguage *cLanguages::GetLanguage(int l) const
// return ALLWAYS a valid cLanguage pointer
// if l is not in the list: write ERROR to syslog, and return default language
{
  const cLanguage *result = GetLanguage_int(l);  // already writes error to syslog if l not found
  if (!result) result = m_defaultLanguage;
  return result;
}

#endif //__TVSCRAPER_CONTENT_CATEGORIES_H
