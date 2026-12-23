# Contributing to the site directory

The directory is compiled into the app. A new entry needs one line in [main/sites.h](main/sites.h). It appears under **All** and its language automatically. There is no 20-site cap.

## Add a page or feed

1. Open a public HTTPS page or publisher feed in Dot Browser. Try opening a story and going back. Check the actual language and look for cookie walls, login requirements or empty pages. Prefer a lightweight page or an RSS feed with HTTPS story links. Avoid duplicates, search engines and pages that need JavaScript.
2. Append a row to the `sites` array. Use the language identifier, a direct address, a short display name and an optional shortcut. For example, the existing NPR row is

   ```c
   {EN, {"https://feeds.npr.org/1001/rss.xml", "NPR News"}, "www.npr.org"},
   ```

   The last field lets users type the publisher's homepage to open this feed. Leave it as `""` for direct links or when the homepage should stay unchanged. Omit the scheme and trailing slash. The shortcut matches an exact host and path, ignoring a leading `www.`, and applies even when another language is selected. Keep shortcuts unique.
3. Run `./simulator.sh --test` for offline checks. Run `./simulator.sh --check-sites` to fetch the directory over HTTPS from your computer and parse each first batch. This uses a temporary profile. Review any failures and verify the site manually. A cookie notice can still pass a parser check.
4. In your pull request, include the site name, language, the URL you tested and what you could read. Mention any limitations. No firmware or private browsing data is needed.

## Add another language

In `main/sites.h`, add an identifier before `LANGUAGE_COUNT` and give it a stable two-letter code and a display name in `languages`. For example, French would use `FR` and `[FR] = {"fr", "Français"},`. Add at least one site tagged with the identifier. Keep existing codes stable so saved preferences survive updates.

Check the picker, site titles and a sample article in the simulator. The fonts cover Latin text. Other scripts may need additional font or layout support. The filter selects sources and leaves the interface and article wording unchanged.
