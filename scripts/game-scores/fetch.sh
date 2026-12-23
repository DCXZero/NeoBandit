#!/bin/bash
# Fetches the data for game scores from Wikidata (CC0) into the current directory:
#   games_sl.csv  games on our consoles and their number of Wikipedia articles (fame)
#   scores.csv    review scores, where Wikidata has them
#   gplat.csv     consoles of the games with review scores
#   labels.csv / labels2.csv   names and alternative names (en, mul and other Latin-script languages)
#   parents.csv   "part of" links to paired versions (e.g. Pokemon LeafGreen -> FireRed and LeafGreen)
# Then: python3 build.py path/to/libretro-db.sqlite write
set -e
P='wd:Q172742 wd:Q135321 wd:Q183259 wd:Q10676 wd:Q186437 wd:Q203992 wd:Q188642 wd:Q184839 wd:Q10677 wd:Q170325 wd:Q170323 wd:Q203597 wd:Q209868 wd:Q751719 wd:Q1063978 wd:Q1047516 wd:Q1136956 wd:Q184198 wd:Q1057377 wd:Q202375 wd:Q206261 wd:Q743222 wd:Q753600 wd:Q753657 wd:Q1046862 wd:Q1061441 wd:Q767631 wd:Q164651 wd:Q1065792 wd:Q1048035 wd:Q939881 wd:Q1977455 wd:Q1759168 wd:Q2703883 wd:Q192851 wd:Q1054350'
q() { curl -s -m 290 "https://query.wikidata.org/sparql" -H "Accept: text/csv" -H "User-Agent: neobandit-db-builder/1.0" --data-urlencode "query=$1"; }
ok() { head -1 "$1" | grep -q "^$2"; }
retry() { for i in 1 2 3 4; do q "$1" > "$2.tmp"; if ok "$2.tmp" "$3"; then mv "$2.tmp" "$2"; return; fi; sleep 20; done; echo "failed: $2"; exit 1; }

retry "SELECT DISTINCT ?g ?val ?by ?qp WHERE { VALUES ?p { $P } ?g wdt:P400 ?p . ?g p:P444 ?s . ?s ps:P444 ?val . OPTIONAL { ?s pq:P447 ?by } OPTIONAL { ?s pq:P400 ?qp } }" scores.csv g,val
retry "SELECT DISTINCT ?g ?p WHERE { VALUES ?p { $P } ?g wdt:P400 ?p . FILTER EXISTS { ?g p:P444 ?s } }" gplat.csv g,p

echo "g,p,sl" > games_sl.csv
for p in $(echo $P | sed 's/wd://g'); do
  retry "SELECT DISTINCT ?g ?sl WHERE { ?g wdt:P400 wd:$p; wdt:P31/wdt:P279* wd:Q7889; wikibase:sitelinks ?sl . }" t.csv g,sl
  tail -n +2 t.csv | sed "s#,#,$p,#" >> games_sl.csv
done

LANGS='"en","mul","es","fr","de","it","pt","nl","sv","en-gb","en-us","ja-latn"'
cut -d, -f1 games_sl.csv gplat.csv | grep entity | sort -u | sed 's#.*/#wd:#' > ids.txt
rm -f ids_*; split -l 1200 ids.txt ids_
echo "g,l,lang,kind" > labels2.csv; echo "g,parent,psl" > parents.csv; : > labels.csv; echo "g,l,lang,kind" > labels.csv
for f in ids_*; do
  V=$(tr '\n' ' ' < $f)
  retry "SELECT ?g ?l ?lang ?kind WHERE { VALUES ?g { $V } { ?g rdfs:label ?l . BIND(\"label\" AS ?kind) } UNION { ?g skos:altLabel ?l . BIND(\"alias\" AS ?kind) } BIND(LANG(?l) AS ?lang) FILTER(?lang IN ($LANGS)) }" t.csv g,l
  tail -n +2 t.csv >> labels2.csv
  retry "SELECT DISTINCT ?g ?parent ?psl WHERE { VALUES ?g { $V } VALUES ?t { wd:Q7889 wd:Q116774927 wd:Q116809654 wd:Q116774997 } ?g wdt:P361 ?parent . ?parent wdt:P31 ?t; wikibase:sitelinks ?psl . }" t.csv g,parent
  tail -n +2 t.csv >> parents.csv
done
rm -f ids_* ids.txt t.csv
