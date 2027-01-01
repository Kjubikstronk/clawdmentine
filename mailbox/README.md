# Clawdmentine's mailbox (optional)

Clawdmentine sees Claude on your own computer without this. You only need the mailbox
if he should also react to Claude in the cloud, for example in projects.

    Claude in the cloud  --HTTPS-->  your mailbox  <--every 4 seconds--  Clawdmentine

It is a tiny [Cloudflare Worker](https://developers.cloudflare.com/workers/) in your own
free account. No computer has to stay on. It stores a state word, a random number per
chat and the time, and drops old entries when new ones arrive.

- **Two keys.** Claude's key can only leave a state, Clawdmentine's key can only read.
- **Good to know:** the board has too little memory for encrypted connections, so his
  key and the state word travel unencrypted. Someone listening on your network could
  see that Claude is "working", and nothing else.
- **Free plan:** one Clawdmentine asks about 22,000 times a day. Cloudflare's free plan
  allows 100,000.

## Set it up

You need your own free accounts at [Cloudflare](https://dash.cloudflare.com/sign-up) and GitHub, and about ten
minutes. Everybody uses their own mailbox. Do the steps in this order.

1. **Install the mailbox.** Press the button below and sign in to Cloudflare.
   - Under **Git account**, press **New GitHub connection**. GitHub asks which repositories Cloudflare may use. Choose
     **Only select repositories** and pick any one. Cloudflare adds the mailbox's own repository itself.
   - Back on the install page, the project name must be `clawdmentine-mailbox`. If it isn't, you are on Cloudflare's
     normal import page, so press the button here again.
   - Tick **Create private Git repository**, leave the rest, and press **Deploy** at the bottom.

   [![Deploy to Cloudflare](https://deploy.workers.cloudflare.com/button)](https://deploy.workers.cloudflare.com/?url=https://github.com/Kjubikstronk/clawdmentine/tree/main/mailbox)
2. **Take your two lines.** When the build is finished, press **Visit** at the top right and then **Show my two lines**.
   They are shown only once, and the first person to press the button gets them. So do this right away: press
   **Copy** at each line and paste it into a note. Don't rely on a screenshot, because reading text from a picture can
   turn an `l` into a `1`, and then the key doesn't work. They are keys: don't share them.
3. **Switch the login page off, if there is one.** If a private window shows a Cloudflare login page at your
   mailbox's address, **Cloudflare Access** is on. Claude and Clawdmentine can't log in, so switch it off for this
   Worker in its settings. The two keys still protect the mailbox. Do this after step 2, not before.
4. **Add the add-on to Claude.** Zip the folder [`helper/cloud-plugin`](../helper/cloud-plugin). On
   [your plugins page](https://claude.ai/customize/plugins), choose **Add**, then **Upload plugin**, pick the zip, and
   press **Upload**. It must then show in your list, switched on, in the account you use Claude with.
5. **Tell Claude's cloud the address.** In your Claude project, open **Project settings**, then **Environment**, and
   press **Edit**. Paste the first line under **Environment variables**, with its quotes: without them the `#` is
   refused. Under network access, add your `workers.dev` address to the allowed domains. Press **Save changes**.
6. **Tell Clawdmentine.** Open his web page, paste the second line under **Cloud work** and press **Save**.

Then start a new cloud session or a new thread. Ones that were already open don't load the add-on.

## It doesn't work

- **Look at the line for Claude's cloud first.** In your project, open **Project settings**, then **Environment**, and
  press **Edit**. It must be one line in this form, with straight quotes and no spaces inside:

  `CLAWDMENTINE_MAILBOX="https://YOUR-MAILBOX.workers.dev#32-letters"`

  Spaces or line breaks can slip in when a long line is copied from a chat, a note or a terminal window. The add-on
  ignores them since version 1.0.1. With an older one, take them out by hand, or install the add-on again (step 4).
  If the line is wrong in another way, Claude tells you at the start of a new session.
- **Is your mailbox's address allowed?** It must be in the allowed domains in the same place, without `https://` and
  without the `#` and what follows.
- **Did you start a new session?** Ones that were already open keep the old line.
- **His own web page** says under **Cloud work** if he reaches the mailbox. He needs the *second* line, and he
  ignores spaces in it too.
- **You lost the lines?** Nobody can show them again, not even the mailbox page. Delete the Worker `clawdmentine-mailbox`
  in Cloudflare and start again at step 1. You get two new lines, so replace both old ones.

Never post either line when you ask for help. They are keys.

## For developers

Test it with `npm install && npm test`.
