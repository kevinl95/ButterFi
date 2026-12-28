# ButterFi privacy

This page explains what ButterFi records about the students who use it, where
that information is kept and for how long, and who can see it. It's written for
schools and libraries that run ButterFi and for students' families.

Each school runs ButterFi in its own AWS account. The ButterFi project doesn't
run a server and receives no student data. Everything below describes ButterFi
as it's published. A school that changes [template.yaml](template.yaml) or the
[web pages](web/) should update this page to match.

## What is kept, and for how long

| Where | What | How long |
|-------|------|----------|
| The student's browser | Pages opened in this session, in memory only | Until the tab is closed or reloaded, or the student presses **New session** |
| The school's logs (CloudWatch) | Device ID, request number, message type, length of the request, and number of chunks sent | 7 days |
| The school's page store (DynamoDB) | Text of each page sent to a dongle, stored under its device ID | Expires after 2 hours by default. AWS then deletes it, which can take a few days |
| The school's request queue (SQS) | The search or address waiting to be fetched, with the device ID | Usually a few seconds, and at most 5 minutes if the fetch fails |

Pages travel over a slow radio link in small pieces, and some get lost. The page
store keeps the pieces so the dongle can ask for missing ones again.

Page text can reveal what a student searched for, because search result pages
usually repeat the search. ButterFi doesn't save the search anywhere else once
the page has been fetched, and its own functions never log searches or
addresses. In one rare case AWS does: if it can't pass a dongle's message to
ButterFi at all, it saves that message, which can include the search, in an error
log for 7 days.

The student browser doesn't use cookies, analytics or ad trackers, and it
doesn't save browsing history to the Chromebook.

## Who can see what

**The school** owns the AWS account, so it can read the logs and any page text
that hasn't been deleted yet. That can show what someone using a particular
dongle read or searched for recently.

**The neighbor** whose Echo or Ring carries the signal can't read it, because
Sidewalk traffic is encrypted.

**Amazon** runs Sidewalk and AWS. It sees which dongle connected, when, how large
the messages were, and which AWS account the dongle belongs to. The school's
ButterFi stack also runs on Amazon's servers.

**Websites and DuckDuckGo** get requests from the school's AWS account. They
don't get the student's IP address, device or location. DuckDuckGo does receive
the words of each search.

**Cloudflare** sees the names of the sites being looked up, because ButterFi uses
[Cloudflare for Families](https://blog.cloudflare.com/introducing-1-1-1-1-for-families/)
to block malware and adult sites. Those lookups also come from the school's AWS
account.

## Keeping students' names out of it

ButterFi records device IDs, not names. The only link between a dongle and a
student is the school's own list of who has which one.

- Don't put a student's name in a device name. Use something like `room204-07`.
- Keep the list of who has which dongle outside AWS, for example on paper with
  the librarian or IT staff.

## What a school can change

- **How long page text is kept:** set `ChunkTTLHours` when creating or updating
  the stack. The default is 2 hours. It has to be long enough for a dongle on a
  slow connection to finish loading a page.
- **How long logs are kept:** change `RetentionInDays` in the template. It's 7
  days for every log that records student activity.
- **Which sites students can open:** see
  [Blocking and allowing sites](README.md#blocking-and-allowing-sites).

A school controls its own AWS account, so it could also add logging that ButterFi
doesn't include. ButterFi can't prevent that. The school's acceptable-use and
student-privacy policies should cover it.
