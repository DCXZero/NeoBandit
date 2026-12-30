---
title: BIOS files
menu: BIOS files
permalink: /wiki/bios/
order: 5
description: Which systems need BIOS files in NeoBandit, and where they go.
---
A BIOS is a console's own software. Most systems don't need one, and NeoBandit doesn't include any.

| System | BIOS | Files |
|---|---|---|
{% for group in site.data.systems %}{% for system in group.systems %}{% if system.bios %}| {{ system.name }} | {% if system.bios == "needed" %}**Needed**{% else %}Recommended{% endif %} | {{ system.bios_files }} |
{% endif %}{% endfor %}{% endfor %}
**Needed:** games don't start without it. **Recommended:** more games work with it.

## Where they go

In the `bios` folder of your NeoBandit folder, or in any of your games folders. Then scan again.

Most files are recognized by what's in them, so their name doesn't matter. Arcade ones need their exact name and stay in their .zip.

## Arcade games

An arcade game may have its BIOS inside its own .zip (common in non-merged sets). If it doesn't, it needs the BIOS .zip, such as `neogeo.zip`:

- **FBNeo:** next to the games, or in the `bios` folder.
- **MAME 2003-Plus:** always in the same folder as the games.

Games from split sets also need their parent's .zip next to them.

## Which ones you need

Settings > Library > BIOS shows which ones were found. **Check BIOS files for your games**, in the same place, lists only those that your own games need and that are missing.
