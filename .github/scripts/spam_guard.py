"""Deletes issue comments that tell readers to run a download-and-execute command.

Bots answer fresh issues with fake fixes such as
iex (irm ("sysc{0}ore.s{1}s" -f "o","b")), which runs a remote script.
Only such commands count: links, videos, logs and normal commands never do.
Comments by the owner, members and collaborators are not checked.
"""

import json
import os
import re
import sys
import urllib.request

# PowerShell: run what was just downloaded.
_EXECUTE = r"(?:\biex\b|invoke-expression|\[scriptblock\]::create)"
_DOWNLOAD = (
    r"(?:\birm\b|\biwr\b|invoke-restmethod|invoke-webrequest|downloadstring|downloaddata|"
    r"net\.webclient|start-bitstransfer|\bcurl\b|\bwget\b)"
)

_RULES = [
    ("PowerShell download and run", None),  # handled in Find: both parts anywhere in the post
    (
        "encoded PowerShell command",
        re.compile(r"\b(?:powershell|pwsh)(?:\.exe)?\b[^\n]{0,200}?\s[-/]e(?:nc?|ncodedcommand|c)?\s+[a-z0-9+/=]{20,}"),
    ),
    ("mshta with a remote script", re.compile(r"\bmshta(?:\.exe)?\b[^\n]{0,40}?(?:https?:|//|\\\\|vbscript:|javascript:)")),
    ("download piped into a shell", re.compile(r"\b(?:curl|wget)\b[^\n|]{0,300}\|\s*(?:sudo\s+)?(?:ba|z|da)?sh\b")),
    ("shell running a download", re.compile(r"\b(?:ba|z)?sh\b\s+(?:-c\s+[\"']?\$\(|<\()\s*(?:curl|wget)\b")),
    ("certutil download", re.compile(r"\bcertutil(?:\.exe)?\b[^\n]{0,80}-urlcache[^\n]{0,120}https?:")),
    ("bitsadmin download", re.compile(r"\bbitsadmin(?:\.exe)?\b[^\n]{0,80}/transfer[^\n]{0,200}https?:")),
    ("rundll32 with a remote file", re.compile(r"\brundll32(?:\.exe)?\b[^\n]{0,120}(?:https?:|\\\\[a-z0-9.-]+\\)")),
    ("regsvr32 with a remote file", re.compile(r"\bregsvr32(?:\.exe)?\b[^\n]{0,80}/i:\s*[\"']?https?:")),
    ("msiexec with a remote package", re.compile(r"\bmsiexec(?:\.exe)?\b[^\n]{0,80}/i\s*[\"']?https?:")),
]


def _normalize(text):
    text = text.lower()
    # cmd escapes (p^owershell), Markdown code marks and zero-width characters
    text = re.sub(r"[\^`\u200b\u200c\u200d\u2060\ufeff]", "", text)
    return re.sub(r"[ \t]+", " ", text)


def Find(text):
    """Returns why the text is malicious, or None."""
    if not text:
        return None
    text = _normalize(text)
    if re.search(_EXECUTE, text) and re.search(_DOWNLOAD, text):
        return _RULES[0][0]
    for reason, rule in _RULES[1:]:
        if rule.search(text):
            return reason
    return None


_TRUSTED = {"OWNER", "MEMBER", "COLLABORATOR"}


def _api(method, url, body=None):
    request = urllib.request.Request(
        url,
        method=method,
        data=None if body is None else json.dumps(body).encode(),
        headers={
            "Authorization": "Bearer " + os.environ["GITHUB_TOKEN"],
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )
    with urllib.request.urlopen(request) as response:
        response.read()


def main():
    event_name = os.environ["GITHUB_EVENT_NAME"]
    with open(os.environ["GITHUB_EVENT_PATH"], encoding="utf-8") as f:
        event = json.load(f)
    comment = event.get("comment")
    if event_name != "issue_comment" or not comment:
        return
    user = comment["user"]["login"]
    if comment.get("author_association") in _TRUSTED or comment["user"].get("type") == "Bot":
        print(f"{user} is trusted, not checked")
        return
    reason = Find(comment.get("body"))
    if not reason:
        print("nothing found")
        return
    # Kept in the log so a wrongly removed comment can be restored.
    print(f"Deleting comment by {user}: {reason}\n----- original text -----\n{comment.get('body')}\n-----")
    _api("DELETE", comment["url"])


if __name__ == "__main__":
    sys.exit(main())
