# Google Play Console: upload checklist for NeoBandit

Everything needed to publish NeoBandit on Google Play, in the order Play Console asks for it.
Keep the answers in sync with [privacy.md](privacy.md).

## 1. Before the first upload

- [ ] **Upload key.** Create it once and keep it safe (password manager + a backup copy). With Play
      App Signing, Google holds the key that signs the app for users; if the upload key is lost,
      Google can reset it. The same key signs the GitHub APKs, and those can't be updated
      without it, so don't lose it.

      ```
      keytool -genkeypair -v -keystore lemuroids-release.jks -alias lemuroids -keyalg RSA -keysize 4096 -validity 10000
      ```
- [ ] **GitHub secrets** (repo Settings > Secrets and variables > Actions):
      `RELEASE_KEYSTORE_BASE64` (`base64 -w0 lemuroids-release.jks`), `RELEASE_KEYSTORE_PASSWORD`,
      `RELEASE_KEY_ALIAS` (`lemuroids`), `RELEASE_KEY_PASSWORD`.
- [ ] **Play bundle (.aab):** the Publish workflow builds it (GitHub > Actions > Publish > Run workflow), as the
      artifact `play-bundle` and in a private draft release. Locally: set `LEMUROIDS_KEYSTORE`, `LEMUROIDS_KEYSTORE_PASSWORD`,
      `LEMUROIDS_KEY_ALIAS`, `LEMUROIDS_KEY_PASSWORD`, then `./gradlew bundlePlayDynamicRelease` in
      `android/`.
- [ ] **Screenshots** (taken on the phone, generic tiles, no game art or console logos): 4–8 phone
      screenshots, 9:16, at least 1080 px wide. For Android TV: at least 1 TV screenshot, 1920×1080.

## 2. Create app

| Field | Answer |
| --- | --- |
| App name | NeoBandit |
| Default language | English (United States) – en-US |
| App or game | App |
| Free or paid | Free (can never be changed to paid later) |
| Declarations | Developer Program Policies: yes. US export laws: yes. |

## 3. Store settings

- App category: **Entertainment**. Tags: Emulator, Retro games (pick the closest offered).
- Contact email: **required and shown publicly**. Use a dedicated address, not a personal one.
- Website: `https://dcxzero.github.io/NeoBandit/`
- External marketing: on.

## 4. Main store listing

Files in `fastlane/metadata/android/en-US/`:

| Field | File / spec |
| --- | --- |
| App name (30) | `title.txt` |
| Short description (80) | `short_description.txt` |
| Full description (4000) | `full_description.txt` |
| App icon 512×512 | `images/icon.png` |
| Feature graphic 1024×500 | `images/featureGraphic.png` |
| Phone screenshots | `images/phoneScreenshots/` |
| Android TV banner 1280×720 | `images/tvBanner.png` |
| TV screenshots 1920×1080 | to take; needed to opt in to Android TV |

## 5. App content (Policy > App content)

**Privacy policy:** `https://dcxzero.github.io/NeoBandit/privacy/` (GitHub Pages, from
`docs/privacy.md`). GitHub's own file pages answer
automated checks with 503, so Play Console can't use them.

**Data deletion link:** `https://dcxzero.github.io/NeoBandit/privacy/#deleting-your-data`

**App access:** All functionality is available without special access (no login).

**Ads:** No ads.

**Advertising ID:** The app does not use an advertising ID (no `AD_ID` permission in the Play build).

**Content rating (IARC questionnaire):**
- Category: **All other app types** (an emulator; no games included).
- Violence, fear, sexuality, language, controlled substances, crude humor, gambling: **No**.
- Users can interact or exchange content: **No**. Shares location: **No**. Digital purchases: **No**.
  Unrestricted internet/web browser: **No**.
- Expected result: Everyone / PEGI 3 / USK 0.

**Target audience and content:** **18 and over** only. The store listing doesn't appeal to children.

**News app:** No. **COVID-19 tracing:** No. **Government app:** No. **Financial features:** None.
**Health:** None.

**Data safety:**
- Collects or shares required user data types: **Yes**, only for the optional Google Drive save
  sync (conservative answer; covers, cores and everything else send no user data).
- Encrypted in transit: **Yes**. Users can request deletion: **Yes** (turn off sync in the app, or
  delete the app data in Google Drive > Settings > Manage apps).
- Data type: **Files and docs**. Collected: **Yes**. Shared: **No**. Processed ephemerally: **No**.
  Required or optional: **Optional** (users choose). Purpose: **App functionality** (backing up the
  user's game saves to their own Google Drive).
- Everything else (location, personal info, financial, health, messages, photos, audio, contacts,
  calendar, app activity, web browsing, app info and performance, device IDs): **not collected**.
  The microphone is passed to Nintendo DS games live and never stored or sent.

**Foreground service permissions:** type **Data sync** (`FOREGROUND_SERVICE_DATA_SYNC`).

> While a game is running, NeoBandit keeps a foreground service so the game's progress (the game's
> save file and the autosave state) is written to the user's storage, and copied to their Google
> Drive if they turned on save sync, when they leave the game or switch apps. Stopping it early would
> lose unsaved progress. It stops as soon as saving is done.
>
> Background tasks (WorkManager, shown as notifications with progress): scanning the user's ROMs
> folder to build the game library, importing saves chosen by the user, downloading covers and
> emulator cores, and syncing saves with the user's Google Drive. Each task is started by the user
> (or by turning the feature on) and shows its progress in a notification.

Video (unlisted YouTube link): start a game, show the notification, leave the game (notification
goes away), then start a library rescan and show its notification.

**Permissions:** `RECORD_AUDIO` is optional, only for Nintendo DS games that use the microphone, and
can be allowed in the first-launch setup or when such a game starts. `WRITE_EXTERNAL_STORAGE` is only for
Android 10 and older, to create the NeoBandit folder. No "All files access", location or contacts.

## 6. Google Drive save sync (OAuth)

One Google Cloud project for every version of the app: the saves are in a folder that belongs to the
project, so all of a user's devices see the same ones.

1. Google Cloud Console > new project "NeoBandit" > enable **Google Drive API**.
2. OAuth consent screen: External; app name NeoBandit; support email; privacy policy URL (above);
   scope `.../auth/drive.appdata` (non-sensitive, no verification review needed). Publish it to
   **In production** so it isn't limited to test users.
3. Credentials > Create OAuth client ID > **Android**: package `app.dcxzero.lemuroids`, SHA-1 of the
   **app signing key** (Play Console > Test and release > App integrity > App signing). Add a second
   Android client with the upload key's SHA-1 to test locally signed builds.
4. For the APKs on GitHub (phones and Android TV): Create OAuth client ID > **TVs and Limited Input
   devices**. Its ID and secret go in the repository's secrets `GOOGLE_TV_CLIENT_ID` and
   `GOOGLE_TV_CLIENT_SECRET`.
5. For Windows and Linux: Create OAuth client ID > **Desktop app**. Secrets `GOOGLE_DESKTOP_CLIENT_ID` and
   `GOOGLE_DESKTOP_CLIENT_SECRET`.

A version built without its secrets has no Drive sync.

## Pending

- [ ] **Google Auth Platform › Audience › Publish app** (status Testing → In production). Until then
      only accounts under Test users can sign in to Drive sync, and sign-ins expire after 7 days. Do
      this before closed testing starts.
- [ ] Foreground service video (one unlisted YouTube video for all four data sync tasks, Drive sync
      included), once Drive sync works on the Play version.

## 7. Testing and release

- [ ] **Internal testing:** upload the .aab, add yourself, install from the Play link, check that
      on-demand cores download (PSP, Dreamcast, arcade) and Drive sync signs in.
- [ ] **Closed testing:** new personal developer accounts need **at least 12 testers opted in for
      14 days in a row** before applying for production. Start this as early as possible.
- [ ] **Production:** apply in Play Console after the 14 days, answer the short questionnaire about
      the test, then roll out.
- [ ] **Android TV:** Advanced settings > Form factors > add Android TV; needs the TV banner and TV
      screenshots, and a TV review (separate from the phone review).

Release notes: `fastlane/metadata/android/en-US/changelogs/<versionCode>.txt` (10200 for 1.2.0).
