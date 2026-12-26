#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define ALLOW_NO_GUI

#define TIMEOUT 1
#define S_TO_MS 1000
#define STREQ(a, b) (strcmp((a), (b)) == 0)
#define DIE(...) do { fprintf(stderr, __VA_ARGS__); return 1; } while(0)

void usage(const char *prog) {
    printf(
        "usage: %s [options] command [args...]\n"
        "\n"
        "Run command and embed its window in the focused window.\n"
        "Ctrl+q closes the embedded window, use -q to change the key.\n"
        "\n"
        "options:\n"
        "  -w, --window-id <id>  embed in this window instead of the focused one\n"
        "  -k, --kill            close the host window when the command's window closes\n"
        "  -q, --quit-key <key>  key that closes the embedded window, e.g. ctrl+shift+q\n"
        "                        modifiers: ctrl, shift, alt, super; key names as in xev\n"
        "  -t, --timeout <sec>   how long to wait for the command's window, default %i\n"
        "  -h, --help            show this help\n"
        "\n"
        "Options go before the command, everything after it is passed on to it.\n"
        "\n"
        "disclaimer: the first new window is embedded, even if another program opened it.\n"
        "\n"
        "example: %s -k mpv video.mp4\n",
        prog, TIMEOUT, prog
    );
}

int xIgnoreError(Display *dpy, XErrorEvent *e) {
    (void)dpy;
    (void)e;
    return 0;
}

int xParseKey(char *combo, unsigned int *modifiers, KeySym *keysym) {
    *modifiers = 0;
    *keysym = NoSymbol;

    for(char *s = strtok(combo, "+"); s; s = strtok(NULL, "+")) {
        if(STREQ(s, "ctrl"))
            *modifiers |= ControlMask;
        else if(STREQ(s, "shift"))
            *modifiers |= ShiftMask;
        else if(STREQ(s, "alt"))
            *modifiers |= Mod1Mask;
        else if(STREQ(s, "super"))
            *modifiers |= Mod4Mask;
        else if((*keysym = XStringToKeysym(s)) == NoSymbol)
            return 0;
    }

    return *keysym != NoSymbol;
}

Window xGetFocusedWindow(Display *display, Window w) {
    Atom property = XInternAtom(display, "_NET_ACTIVE_WINDOW", False);
    long long_offset = 0, long_length = 1;
    Bool delete = False;
    Atom req_type = XA_WINDOW;
    Atom actual_type_return;
    int actual_format_return;
    unsigned long nitems_return = 0;
    unsigned long bytes_after_return;
    unsigned char *prop_return = NULL;
    Window focused = None;

    int res = XGetWindowProperty(display, w, property, long_offset, long_length, delete, req_type,
        &actual_type_return, &actual_format_return, &nitems_return,
        &bytes_after_return, &prop_return);

    if(res == Success && prop_return) {
        if(nitems_return >= 1)
            focused = *(Window *)prop_return;
        XFree(prop_return);
    }

    return focused;
}

void xCloseWindow(Display *display, Window w) {
    Atom wm_protocols = XInternAtom(display, "WM_PROTOCOLS", False);
    Atom wm_delete_window = XInternAtom(display, "WM_DELETE_WINDOW", False);
    Atom *protocols_return = NULL;
    int count_return = 0;
    int polite = 0;

    if(XGetWMProtocols(display, w, &protocols_return, &count_return)) {
        for(int i = 0; i < count_return; ++i) {
            if(protocols_return[i] == wm_delete_window)
                polite = 1;
        }
        XFree(protocols_return);
    }

    if(polite) {
        Bool propagate = False;
        long event_mask = NoEventMask;
        XEvent event_send = { .xclient = {
            .type = ClientMessage,
            .window = w,
            .message_type = wm_protocols,
            .format = 32,
            .data.l = { (long)wm_delete_window, CurrentTime },
        } };
        XSendEvent(display, w, propagate, event_mask, &event_send);
    } else {
        XKillClient(display, w);
    }
}

Window xForkExec(Display *display, Window w, char *cmd[], int timeout) {
    XSelectInput(display, DefaultRootWindow(display), SubstructureNotifyMask);
    XSync(display, False);

    pid_t pid = fork();
    if(pid == 0) {
#ifndef ALLOW_NO_GUI
        setsid();
#endif
        execvp(cmd[0], cmd);
        perror(cmd[0]);
        _exit(127);
    }
#ifdef ALLOW_NO_GUI
    signal(SIGINT, SIG_IGN);
#endif

    struct pollfd pfd = { .fd = ConnectionNumber(display), .events = POLLIN };
    for(;;) {
        while(!XPending(display)) {
            if(poll(&pfd, 1, timeout * S_TO_MS) == 0) {
#ifdef ALLOW_NO_GUI
                int status = 0;
                waitpid(pid, &status, 0);
                exit(WIFEXITED(status) ? WEXITSTATUS(status) : 1);
#else
                kill(-pid, SIGTERM);
                return None;
#endif
            }
        }

        XEvent ev;
        XNextEvent(display, &ev);
        if(ev.type == CreateNotify && !ev.xcreatewindow.override_redirect) {
            XSetWindowAttributes hide = { .override_redirect = True };
            XChangeWindowAttributes(display, ev.xcreatewindow.window, CWOverrideRedirect, &hide);
            XSelectInput(display, ev.xcreatewindow.window, StructureNotifyMask);
        } else if(ev.type == MapNotify && ev.xmap.event == ev.xmap.window && ev.xmap.window != w) {
            return ev.xmap.window;
        }
    }
}

void xEmbedWindow(Display *display, Window w, Window parent) {
    XWindowAttributes window_attributes_return;

    XGetWindowAttributes(display, parent, &window_attributes_return);
    XResizeWindow(display, w, window_attributes_return.width, window_attributes_return.height);
    XReparentWindow(display, w, parent, 0, 0);
}

int main(int argc, char *argv[]) {
    // Parse args
    const struct option long_opts[] = {
        {"window-id", required_argument, NULL, 'w'},
        {"kill", no_argument, NULL, 'k'},
        {"quit-key", required_argument, NULL, 'q'},
        {"timeout", required_argument, NULL, 't'},
        {"help", no_argument, NULL, 'h'},
        {0},
    };

    Window win = None;
    int kill = 0;
    int timeout = TIMEOUT;
    unsigned int modifiers = ControlMask;
    KeySym keysym = XK_q;

    int c;
    while((c = getopt_long(argc, argv, "+w:kq:t:h", long_opts, NULL)) != -1) {
        switch(c) {
            case 'w':
                if((win = strtoul(optarg, NULL, 0)) == None)
                    DIE("%s: invalid window id\n", argv[0]);
                break;
            case 'k': kill = 1; break;
            case 'q':
                if(!xParseKey(optarg, &modifiers, &keysym))
                    DIE("%s: invalid quit key\n", argv[0]);
                break;
            case 't':
                if((timeout = atoi(optarg)) <= 0)
                    DIE("%s: invalid timeout\n", argv[0]);
                break;
            case 'h': usage(argv[0]); return 0;
            default: usage(argv[0]); return 1;
        }
    }

    if(argc - optind == 0)
        DIE("%s: not enough args\n", argv[0]);

    // Setup child process
    char **cmd = &argv[optind];
    Display *dpy;
    Window root;
    Window term = win;
    Window child;
    XWindowAttributes attributes;
    KeyCode keycode;

    XSetErrorHandler(xIgnoreError);

    if(!(dpy = XOpenDisplay(NULL)))
        DIE("%s: cannot open display\n", argv[0]);

    root = DefaultRootWindow(dpy);

    if(term == None && (term = xGetFocusedWindow(dpy, root)) == None)
        DIE("%s: no focused window\n", argv[0]);

    if(!XGetWindowAttributes(dpy, term, &attributes))
        DIE("%s: no such window\n", argv[0]);

    if((keycode = XKeysymToKeycode(dpy, keysym)) == 0)
        DIE("%s: quit key is not on this keyboard\n", argv[0]);

    XSelectInput(dpy, term, StructureNotifyMask);

    if((child = xForkExec(dpy, term, cmd, timeout)) == None)
        DIE("%s: no window from %s\n", argv[0], cmd[0]);

    XGrabKey(dpy, keycode, modifiers, term, True, GrabModeAsync, GrabModeAsync);
    xEmbedWindow(dpy, child, term);

    // Run event
    XEvent ev;
    for(;;) {
        XNextEvent(dpy, &ev);
        if(ev.type == MapNotify && ev.xmap.window == child) {
            XSetInputFocus(dpy, child, RevertToParent, CurrentTime);
        } else if(ev.type == ConfigureNotify && ev.xconfigure.window == term) {
            XResizeWindow(dpy, child, ev.xconfigure.width, ev.xconfigure.height);
        } else if(ev.type == KeyPress) {
            xCloseWindow(dpy, child);
        } else if(ev.type == DestroyNotify && ev.xdestroywindow.window == child) {
            if(kill) {
                xCloseWindow(dpy, term);
                XFlush(dpy);
            }
            wait(NULL);
            return 0;
        }
    }
}
