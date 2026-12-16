#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif
#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <ctime>
#include <cstdlib>
#include <sstream>
#include <iomanip>
#include <algorithm>

// Window dimensions
const int WIN_W = 1600;
const int WIN_H = 900;
const float PI = 3.14159265f;
enum NodeType { ROUTER, L3_SWITCH, L2_SWITCH, AP, PC, PRINTER, LAPTOP, PHONE, SERVER };
enum LinkType { ETH_STRAIGHT, ETH_CROSS, SERIAL_WAN, WIRELESS, VPN_TUNNEL };
enum NodeID {
    HQ_ROUTER = 0, BR_ROUTER, ISP1, ISP2,
    OFF_ML1, OFF_ML2, ADM_ML1, ADM_ML2,
    SSS_SW, SRV_DHCP, SRV_DNS, SRV_EMAIL, SRV_WEB,

    // Office Building (VLAN 10, 20, 30, 40)
    SW1, PC1, PRN1, AP1, LAP1, SMT1,
    SW2, PC2, PRN2, AP2, LAP2, SMT2,
    SW3, PC3, PRN3, AP3, LAP3, SMT3,
    SW4, PC4, PRN4, AP4, LAP4, SMT4,

    // Administration Building (VLAN 80, 90, 100, 110)
    SW5, PC5, PRN5, AP5, LAP5, SMT5,
    SW6, PC6, PRN6, AP6, LAP6, SMT6,
    SW7, PC7, PRN7, AP7, LAP7, SMT7,
    SW8, PC8, PRN8, AP8, LAP8, SMT8,
    NODE_COUNT
};
struct Node {
    int id;
    std::string name;
    std::string subtext;
    float x, y;
    NodeType type;
};
struct Link {
    int u, v;
    LinkType type;
    float glow;
};
struct PDUEntry {
    std::string status;
    std::string src;
    std::string dst;
    std::string type;
    float r, g, b;
    float elapsedSec;
    bool finished;
};
struct Packet {
    std::vector<int> path;
    int currentHop;
    float progress;
    float speed;
    float r, g, b;
    std::string label;
    std::string scenarioTag;
    int pduLogIdx;
    bool active;
    bool vpnCapable;
    bool dropAtEnd;
};
struct PulseEffect {
    float x, y;
    float radius;
    float maxRadius;
    float alpha;
    float r, g, b;
    bool isDropX;
    std::string caption;
};
std::vector<Node> nodes(NODE_COUNT);
std::vector<Link> links;
std::vector<Packet> packets;
std::vector<PulseEffect> pulses;
std::vector<PDUEntry> pduLog;

// Simulation states
bool autoDemo = true;
bool isPaused = false;
bool isp1Down = false;
float speedMultiplier = 1.0f;
float simTime = 0.0f;
float vpnTunnelGlow = 0.0f;
std::string liveBanner = "Ready | Press [1]-[5] to run scenarios, [F] to toggle ISP1 outage, [SPACE] for Auto-Demo";

// Drawing Utilities
int getTextWidth(void* font, const std::string& text) {
    int w = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        w += glutBitmapWidth(font, text[i]);
    }
    return w;
}
void drawText(float x, float y, const std::string& text, void* font = GLUT_BITMAP_HELVETICA_10,
              float r = 0.1f, float g = 0.1f, float b = 0.1f) {
    glColor3f(r, g, b);
    glRasterPos2f(x, y);
    for (size_t i = 0; i < text.size(); ++i) {
        glutBitmapCharacter(font, text[i]);
    }
}
void drawCenteredText(float cx, float y, const std::string& text, void* font = GLUT_BITMAP_HELVETICA_10,
                      float r = 0.1f, float g = 0.1f, float b = 0.1f) {
    int w = getTextWidth(font, text);
    drawText(cx - w * 0.5f, y, text, font, r, g, b);
}
void drawBox(float x, float y, float w, float h, float r, float g, float b,
             float alpha = 1.0f, bool border = true, bool dashed = false,
             float br = 0.25f, float bg = 0.25f, float bb = 0.25f, float bw = 1.1f) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, alpha);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    if (border) {
        if (dashed) {
            glEnable(GL_LINE_STIPPLE);
            glLineStipple(2, 0xAAAA);
        }
        glColor3f(br, bg, bb);
        glLineWidth(bw);
        glBegin(GL_LINE_LOOP);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
        if (dashed) glDisable(GL_LINE_STIPPLE);
    }
    glDisable(GL_BLEND);
}
void drawEllipse(float cx, float cy, float rx, float ry, float r, float g, float b,
                 float alpha = 1.0f, bool dashedBorder = false,
                 float br = 0.45f, float bg = 0.45f, float bb = 0.45f, float bw = 1.1f) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, alpha);
    glBegin(GL_POLYGON);
    for (int i = 0; i < 64; ++i) {
        float theta = 2.0f * PI * i / 64.0f;
        glVertex2f(cx + rx * cosf(theta), cy + ry * sinf(theta));
    }
    glEnd();
    if (dashedBorder) {
        glEnable(GL_LINE_STIPPLE);
        glLineStipple(2, 0xCCCC);
    }
    glColor4f(br, bg, bb, 0.85f);
    glLineWidth(bw);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 64; ++i) {
        float theta = 2.0f * PI * i / 64.0f;
        glVertex2f(cx + rx * cosf(theta), cy + ry * sinf(theta));
    }
    glEnd();
    if (dashedBorder) glDisable(GL_LINE_STIPPLE);
    glDisable(GL_BLEND);
}
void drawCircleOutline(float cx, float cy, float radius, float r, float g, float b, float alpha, float lw = 2.0f) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, alpha);
    glLineWidth(lw);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 40; ++i) {
        float a = 2.0f * PI * i / 40.0f;
        glVertex2f(cx + radius * cosf(a), cy + radius * sinf(a));
    }
    glEnd();
    glDisable(GL_BLEND);
}

// Cisco Packet Tracer red serial lightning-bolt cable
void drawSerialLightning(float x1, float y1, float x2, float y2, float r, float g, float b, float lw) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.0f) return;
    float ux = dx / len, uy = dy / len;
    float nx = -uy, ny = ux;
    float mx = (x1 + x2) * 0.5f;
    float my = (y1 + y2) * 0.5f;
    float p1x = mx - ux * 8.0f + nx * 7.0f;
    float p1y = my - uy * 8.0f + ny * 7.0f;
    float p2x = mx + ux * 8.0f - nx * 7.0f;
    float p2y = my + uy * 8.0f - ny * 7.0f;
    glColor3f(r, g, b);
    glLineWidth(lw);
    glBegin(GL_LINE_STRIP);
    glVertex2f(x1, y1);
    glVertex2f(p1x, p1y);
    glVertex2f(p2x, p2y);
    glVertex2f(x2, y2);
    glEnd();
}

// Oriented green/red Cisco link status triangle
void drawLinkTriangle(float x, float y, float dx, float dy, bool isUp) {
    float nx = -dy, ny = dx;
    if (isUp) glColor3f(0.12f, 0.78f, 0.18f);
    else      glColor3f(0.90f, 0.12f, 0.12f);
    glBegin(GL_TRIANGLES);
    glVertex2f(x + dx * 6.0f, y + dy * 6.0f);
    glVertex2f(x - dx * 4.0f + nx * 4.0f, y - dy * 4.0f + ny * 4.0f);
    glVertex2f(x - dx * 4.0f - nx * 4.0f, y - dy * 4.0f - ny * 4.0f);
    glEnd();
}

// Visual Effects & PDU Logging
void spawnPulse(float x, float y, float r, float g, float b, float maxR = 30.0f,
                bool isDropX = false, const std::string& caption = "") {
    pulses.push_back({x, y, 8.0f, maxR, 0.95f, r, g, b, isDropX, caption});
}
int addPDULog(const std::string& src, const std::string& dst, const std::string& type,
              float r, float g, float b) {
    pduLog.push_back({"In Progress", src, dst, type, r, g, b, 0.0f, false});
    if (pduLog.size() > 6) {
        pduLog.erase(pduLog.begin());
        for (size_t i = 0; i < packets.size(); ++i) {
            if (packets[i].pduLogIdx >= 0) packets[i].pduLogIdx--;
        }
    }
    return (int)pduLog.size() - 1;
}
void highlightLink(int u, int v) {
    for (size_t i = 0; i < links.size(); ++i) {
        if ((links[i].u == u && links[i].v == v) || (links[i].u == v && links[i].v == u)) {
            links[i].glow = 1.0f;
        }
    }
}
void spawnPacket(const std::vector<int>& path, const std::string& label, const std::string& tag,
                 float r, float g, float b, float speed, int logIdx,
                 bool vpnCapable = false, bool dropAtEnd = false) {
    if (path.size() < 2) return;
    packets.push_back({path, 0, 0.0f, speed, r, g, b, label, tag, logIdx, true, vpnCapable, dropAtEnd});
    const Node& startNode = nodes[path[0]];
    spawnPulse(startNode.x, startNode.y, r, g, b, 26.0f);
    highlightLink(path[0], path[1]);
}

// 5 Interactive Networking Scenarios
// Scenario 1: Inter-VLAN ICMP Ping & Reply (PC 1 -> Laptop 7)
void triggerScenario1_ICMP() {
    int wanIsp = isp1Down ? ISP2 : ISP1;
    std::vector<int> path = {PC1, SW1, OFF_ML1, HQ_ROUTER, wanIsp, BR_ROUTER, ADM_ML1, SW7, AP7, LAP7};
    int logIdx = addPDULog("PC 1 (VLAN 10)", "Laptop 7 (VLAN 100)", "ICMP", 0.12f, 0.78f, 0.25f);
    spawnPacket(path, "ICMP Echo Req", "ICMP_REQ", 0.12f, 0.78f, 0.25f, 0.022f, logIdx);
    liveBanner = isp1Down
        ? "Scenario 1: ICMP Ping (PC 1 -> Laptop 7) rerouted via BACKUP ISP2 (OSPF Area 10)"
        : "Scenario 1: ICMP Ping (PC 1 -> Laptop 7) via MAIN ISP1 & Single-Area OSPF Area 10";
}

// Scenario 2: Site-to-Site IPSec VPN Tunnel (PC 2 -> PC 6)
void triggerScenario2_VPN() {
    std::vector<int> path = {PC2, SW2, OFF_ML2, HQ_ROUTER, BR_ROUTER, ADM_ML2, SW6, PC6};
    int logIdx = addPDULog("PC 2 (VLAN 20)", "PC 6 (VLAN 90)", "IPSec/ESP", 0.96f, 0.56f, 0.05f);
    spawnPacket(path, "VPN Payload", "VPN_REQ", 0.96f, 0.56f, 0.05f, 0.020f, logIdx, true);
    liveBanner = "Scenario 2: Site-to-Site IPSec VPN Tunnel (PC 2 -> PC 6) | Encrypting at HQ-Router (ACL 110)";
}

// Scenario 3: Multi-Stage DNS Resolution + Web Server Fetch (Laptop 5 -> VLAN 70 Servers)
void triggerScenario3_ServerFlow() {
    std::vector<int> dnsPath = {LAP5, AP5, SW5, ADM_ML1, BR_ROUTER, HQ_ROUTER, SSS_SW, SRV_DNS};
    int logIdx = addPDULog("Laptop 5 (VLAN 80)", "DNS -> Web Server", "DNS/HTTP", 0.55f, 0.25f, 0.88f);
    spawnPacket(dnsPath, "DNS Query", "DNS_QRY", 0.55f, 0.25f, 0.88f, 0.025f, logIdx);
    liveBanner = "Scenario 3: Stage 1/2 - Laptop 5 resolving domain via VLAN 70 DNS Server";
}

// Scenario 4: Main ISP Outage & Redundant Backup Failover (PC 3 -> Laptop 8)
void triggerScenario4_Failover() {
    isp1Down = true;
    spawnPulse(nodes[ISP1].x, nodes[ISP1].y, 0.95f, 0.15f, 0.15f, 52.0f, true, "MAIN ISP DOWN!");
    std::vector<int> path = {PC3, SW3, OFF_ML2, HQ_ROUTER, ISP2, BR_ROUTER, ADM_ML2, SW8, AP8, LAP8};
    int logIdx = addPDULog("PC 3 (VLAN 30)", "Laptop 8 (VLAN 110)", "OSPF Failover", 0.05f, 0.62f, 0.92f);
    spawnPacket(path, "Failover Data", "FAIL_REQ", 0.05f, 0.62f, 0.92f, 0.022f, logIdx);
    liveBanner = "Scenario 4: MAIN ISP1 FAILED! OSPF converged traffic to BACKUP ISP2 & Secondary L3 Switches";
}

// Scenario 5: PAT + ACL Rule 110 Packet Drop (Unauthorized SMT 4 -> Blocked at HQ-Router)
void triggerScenario5_ACLDrop() {
    std::vector<int> path = {SMT4, AP4, SW4, OFF_ML2, HQ_ROUTER};
    int logIdx = addPDULog("SMT 4 (VLAN 40)", "External (Blocked)", "ACL 110 Drop", 0.90f, 0.18f, 0.18f);
    spawnPacket(path, "Restricted Telnet", "ACL_DROP", 0.90f, 0.18f, 0.18f, 0.022f, logIdx, false, true);
    liveBanner = "Scenario 5: Unauthorized traffic from SMT 4 inspected & blocked at HQ-Router (PAT+ACL1)";
}

// Topology Initialization
void setNode(NodeID id, const std::string& name, float x, float y, NodeType type, const std::string& sub = "") {
    nodes[id] = {id, name, sub, x, y, type};
}
void addLink(int u, int v, LinkType type) {
    links.push_back({u, v, type, 0.0f});
}
void initTopology() {
    // Core Routers & ISPs
    setNode(HQ_ROUTER, "2911 HQ-Router", 625, 515, ROUTER);
    setNode(BR_ROUTER, "2911 BR-Router", 975, 515, ROUTER);
    setNode(ISP1, "2811 ISP1", 710, 735, ROUTER, "MAIN ISP");
    setNode(ISP2, "2811 ISP2", 890, 735, ROUTER, "BACKUP ISP");

    // Multilayer L3 Distribution Switches
    setNode(OFF_ML1, "3650-24PS", 455, 625, L3_SWITCH, "Office-Multilayer");
    setNode(OFF_ML2, "3650-24PS", 455, 305, L3_SWITCH, "Office-Multilayer2");
    setNode(ADM_ML1, "3650-24PS", 1145, 625, L3_SWITCH, "Admin-Multilayer");
    setNode(ADM_ML2, "3650-24PS", 1145, 305, L3_SWITCH, "Admin-Multilayer2");

    // Server-Side Network (VLAN 70)
    setNode(SSS_SW,    "SSS-SW",       800, 368, L2_SWITCH, "2960-24TT");
    setNode(SRV_DHCP,  "DHCP Server",  710, 315, SERVER);
    setNode(SRV_DNS,   "DNS Server",   765, 248, SERVER);
    setNode(SRV_EMAIL, "Email Server", 835, 248, SERVER);
    setNode(SRV_WEB,   "Web Server",   890, 315, SERVER);

    // Office Building 4 VLAN Rows
    float vlanBaseY[4] = {620, 464, 308, 152};
    NodeID offBase[4] = {SW1, SW2, SW3, SW4};
    for (int i = 0; i < 4; ++i) {
        float by = vlanBaseY[i];
        int b = offBase[i];
        std::string idx = std::to_string(i + 1);
        setNode((NodeID)(b + 0), "SW" + idx,      294, by + 72,  L2_SWITCH, "2960-24TT");
        setNode((NodeID)(b + 1), "PC " + idx,     212, by + 104, PC);
        setNode((NodeID)(b + 2), "Printer " + idx,212, by + 38,  PRINTER);
        setNode((NodeID)(b + 3), "AP " + idx,     138, by + 72,  AP);
        setNode((NodeID)(b + 4), "Laptop " + idx,  62, by + 106, LAPTOP);
        setNode((NodeID)(b + 5), "SMT" + idx,      62, by + 38,  PHONE);
    }

    // Administration Building 4 VLAN Rows
    NodeID admBase[4] = {SW5, SW6, SW7, SW8};
    for (int i = 0; i < 4; ++i) {
        float by = vlanBaseY[i];
        int b = admBase[i];
        std::string idx = std::to_string(i + 5);
        setNode((NodeID)(b + 0), "SW " + idx,     1306, by + 72,  L2_SWITCH, "2960-24TT");
        setNode((NodeID)(b + 1), "PC " + idx,     1388, by + 104, PC);
        setNode((NodeID)(b + 2), "Printer " + idx,1388, by + 38,  PRINTER);
        setNode((NodeID)(b + 3), "AP" + idx,      1462, by + 72,  AP);
        setNode((NodeID)(b + 4), "Laptop" + idx,  1538, by + 106, LAPTOP);
        setNode((NodeID)(b + 5), "SMT" + idx,     1538, by + 38,  PHONE);
    }

    // --- WAN Serial Links (Red Zig-Zag) ---
    addLink(HQ_ROUTER, ISP1, SERIAL_WAN);
    addLink(HQ_ROUTER, ISP2, SERIAL_WAN);
    addLink(BR_ROUTER, ISP1, SERIAL_WAN);
    addLink(BR_ROUTER, ISP2, SERIAL_WAN);
    addLink(HQ_ROUTER, BR_ROUTER, SERIAL_WAN);
    addLink(HQ_ROUTER, BR_ROUTER, VPN_TUNNEL);

    // Core to Distribution & Server Switch
    addLink(HQ_ROUTER, OFF_ML1, ETH_STRAIGHT);
    addLink(HQ_ROUTER, OFF_ML2, ETH_STRAIGHT);
    addLink(HQ_ROUTER, SSS_SW,  ETH_STRAIGHT);
    addLink(BR_ROUTER, ADM_ML1, ETH_STRAIGHT);
    addLink(BR_ROUTER, ADM_ML2, ETH_STRAIGHT);

    // Server Links
    addLink(SSS_SW, SRV_DHCP,  ETH_STRAIGHT);
    addLink(SSS_SW, SRV_DNS,   ETH_STRAIGHT);
    addLink(SSS_SW, SRV_EMAIL, ETH_STRAIGHT);
    addLink(SSS_SW, SRV_WEB,   ETH_STRAIGHT);

    // Office Distribution Mesh & End Devices
    for (int i = 0; i < 4; ++i) {
        int b = offBase[i];
        addLink(OFF_ML1, b, ETH_CROSS);
        addLink(OFF_ML2, b, ETH_CROSS);
        addLink(b, b + 1, ETH_STRAIGHT); // SW -> PC
        addLink(b, b + 2, ETH_STRAIGHT); // SW -> Printer
        addLink(b, b + 3, ETH_STRAIGHT); // SW -> AP
        addLink(b + 3, b + 4, WIRELESS); // AP -> Laptop
        addLink(b + 3, b + 5, WIRELESS); // AP -> Smartphone
    }

    // Admin Distribution Mesh & End Devices
    for (int i = 0; i < 4; ++i) {
        int b = admBase[i];
        addLink(ADM_ML1, b, ETH_CROSS);
        addLink(ADM_ML2, b, ETH_CROSS);
        addLink(b, b + 1, ETH_STRAIGHT);
        addLink(b, b + 2, ETH_STRAIGHT);
        addLink(b, b + 3, ETH_STRAIGHT);
        addLink(b + 3, b + 4, WIRELESS);
        addLink(b + 3, b + 5, WIRELESS);
    }
}

// Detailed Cisco-Style Device Icons
void drawNodeIcon(const Node& n) {
    float x = n.x, y = n.y;
    bool down = (n.id == ISP1 && isp1Down);
    switch (n.type) {
        case ROUTER: {
            float cr = down ? 0.65f : 0.16f, cg = down ? 0.25f : 0.56f, cb = down ? 0.25f : 0.72f;
            // 3D cylinder base
            drawBox(x - 21, y - 10, 42, 12, cr * 0.75f, cg * 0.75f, cb * 0.75f, 1.0f, false);
            drawEllipse(x, y - 10, 21, 9, cr * 0.75f, cg * 0.75f, cb * 0.75f, 1.0f, false, 0.1f, 0.3f, 0.4f);
            // Cylinder top
            drawEllipse(x, y + 2, 21, 9, cr, cg, cb, 1.0f, false, 0.1f, 0.3f, 0.4f);
            // White crossing arrows
            glColor3f(1.0f, 1.0f, 1.0f);
            glLineWidth(1.6f);
            glBegin(GL_LINES);
            glVertex2f(x - 11, y + 2); glVertex2f(x + 11, y + 2);
            glVertex2f(x, y - 3);      glVertex2f(x, y + 7);
            glEnd();
            break;
        }
        case L3_SWITCH: {
            drawBox(x - 17, y - 15, 34, 30, 0.14f, 0.52f, 0.70f, 1.0f, true, false, 0.08f, 0.30f, 0.42f, 1.4f);
            drawCircleOutline(x, y, 7.0f, 1.0f, 1.0f, 1.0f, 0.9f, 1.4f);
            glColor3f(1.0f, 1.0f, 1.0f);
            glLineWidth(1.4f);
            glBegin(GL_LINES);
            glVertex2f(x - 13, y); glVertex2f(x + 13, y);
            glVertex2f(x, y - 11); glVertex2f(x, y + 11);
            glVertex2f(x - 9, y - 9); glVertex2f(x + 9, y + 9);
            glVertex2f(x - 9, y + 9); glVertex2f(x + 9, y - 9);
            glEnd();
            break;
        }
        case L2_SWITCH: {
            drawBox(x - 19, y - 8, 38, 16, 0.18f, 0.58f, 0.74f, 1.0f, true, false, 0.1f, 0.32f, 0.45f, 1.2f);
            glColor3f(1.0f, 1.0f, 1.0f);
            glLineWidth(1.3f);
            glBegin(GL_LINES);
            glVertex2f(x - 12, y + 3); glVertex2f(x + 10, y + 3);
            glVertex2f(x - 10, y - 3); glVertex2f(x + 12, y - 3);
            glEnd();
            break;
        }
        case AP: {
            drawBox(x - 14, y - 6, 28, 12, 0.25f, 0.62f, 0.75f, 1.0f, true, false, 0.15f, 0.35f, 0.45f);
            glColor3f(0.15f, 0.15f, 0.15f);
            glLineWidth(1.6f);
            glBegin(GL_LINES);
            glVertex2f(x - 7, y + 6); glVertex2f(x - 11, y + 16);
            glVertex2f(x + 7, y + 6); glVertex2f(x + 11, y + 16);
            glEnd();
            break;
        }
        case PC: {
            drawBox(x - 12, y - 5, 24, 17, 0.20f, 0.52f, 0.70f);
            drawBox(x - 9,  y - 2, 18, 11, 0.72f, 0.90f, 0.98f, 1.0f, false);
            drawBox(x - 4,  y - 9,  8,  4, 0.30f, 0.45f, 0.55f, 1.0f, false);
            drawBox(x - 13, y - 12, 26, 3, 0.25f, 0.40f, 0.50f);
            break;
        }
        case PRINTER: {
            drawBox(x - 12, y - 8, 24, 13, 0.28f, 0.55f, 0.68f);
            drawBox(x - 8,  y + 5, 16,  6, 0.96f, 0.96f, 0.98f);
            drawBox(x - 7,  y - 6, 14,  4, 0.85f, 0.92f, 0.96f, 1.0f, false);
            break;
        }
        case LAPTOP: {
            drawBox(x - 11, y - 2, 22, 14, 0.22f, 0.55f, 0.72f);
            drawBox(x - 8,  y + 1, 16,  9, 0.75f, 0.92f, 0.99f, 1.0f, false);
            drawBox(x - 15, y - 7, 30,  5, 0.30f, 0.48f, 0.58f);
            break;
        }
        case PHONE: {
            drawBox(x - 7, y - 11, 14, 22, 0.22f, 0.50f, 0.65f);
            drawBox(x - 5, y - 7,  10, 15, 0.75f, 0.92f, 0.98f, 1.0f, false);
            break;
        }
        case SERVER: {
            drawBox(x - 11, y - 16, 22, 32, 0.24f, 0.50f, 0.68f);
            drawBox(x - 8,  y + 8,  16,  4, 0.75f, 0.90f, 0.98f, 1.0f, false);
            drawBox(x - 8,  y + 1,  16,  4, 0.75f, 0.90f, 0.98f, 1.0f, false);
            // Blinking green status LED
            float blink = (sinf(simTime * 6.0f + n.id) > 0.0f) ? 1.0f : 0.3f;
            drawBox(x - 7, y - 11, 4, 3, 0.1f, blink, 0.2f, 1.0f, false);
            break;
        }
    }

    // Red X over ISP1 when down
    if (down) {
        glColor3f(0.95f, 0.1f, 0.1f);
        glLineWidth(3.0f);
        glBegin(GL_LINES);
        glVertex2f(x - 18, y - 14); glVertex2f(x + 18, y + 14);
        glVertex2f(x - 18, y + 14); glVertex2f(x + 18, y - 14);
        glEnd();
    }

    // Labels
    float labelY = (n.type == SERVER) ? (y - 27) : (y - 21);
    drawCenteredText(x, labelY, n.name, GLUT_BITMAP_HELVETICA_10, 0.08f, 0.08f, 0.08f);
    if (!n.subtext.empty()) {
        if (n.id == ISP1 || n.id == ISP2) {
            drawCenteredText(x, y + 19, n.subtext, GLUT_BITMAP_HELVETICA_10,
                             down ? 0.85f : 0.15f, down ? 0.1f : 0.15f, down ? 0.1f : 0.15f);
        } else {
            drawCenteredText(x, labelY - 11, n.subtext, GLUT_BITMAP_HELVETICA_10, 0.25f, 0.25f, 0.30f);
        }
    }
}

// Packet Icon
void drawPacket(const Packet& p) {
    const Node& u = nodes[p.path[p.currentHop]];
    const Node& v = nodes[p.path[p.currentHop + 1]];
    float px = u.x + (v.x - u.x) * p.progress;
    float py = u.y + (v.y - u.y) * p.progress;
    bool inTunnel = p.vpnCapable &&
        ((u.id == HQ_ROUTER && v.id == BR_ROUTER) || (u.id == BR_ROUTER && v.id == HQ_ROUTER));
    if (inTunnel) py -= 12.0f;
    float cr = inTunnel ? 1.0f : p.r;
    float cg = inTunnel ? 0.72f : p.g;
    float cb = inTunnel ? 0.05f : p.b;

    // Soft halo behind packet
    drawCircleOutline(px, py, 16.0f, cr, cg, cb, 0.45f, 2.2f);

    // Envelope body
    drawBox(px - 12, py - 8, 24, 16, cr, cg, cb, 0.96f, true, false, 0.1f, 0.1f, 0.1f, 1.3f);
    glColor3f(1.0f, 1.0f, 1.0f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(px - 12, py + 8);
    glVertex2f(px, py - 1);
    glVertex2f(px + 12, py + 8);
    glEnd();

    // Small padlock indicator when encrypted inside IPSec Tunnel
    if (inTunnel) {
        drawBox(px + 7, py + 3, 9, 8, 0.15f, 0.15f, 0.15f, 1.0f, true, false, 1.0f, 0.9f, 0.2f, 1.2f);
        drawCircleOutline(px + 11.5f, py + 12.0f, 3.0f, 0.95f, 0.85f, 0.15f, 1.0f, 1.4f);
    }

    // Pill tag above packet
    std::string tagText = inTunnel ? "ESP ENCRYPTED" : p.label;
    int tw = getTextWidth(GLUT_BITMAP_HELVETICA_10, tagText);
    drawBox(px - tw * 0.5f - 5, py + 12, tw + 10, 15, 1.0f, 1.0f, 1.0f, 0.92f, true, false, cr, cg, cb, 1.1f);
    drawCenteredText(px, py + 16, tagText, GLUT_BITMAP_HELVETICA_10, 0.08f, 0.08f, 0.08f);
}

// Background Regions & Labels
void drawTopologyZones() {
    // Three main section frames
    drawBox(12,   135, 543, 698, 1.0f, 1.0f, 1.0f, 1.0f, true, false, 0.35f, 0.35f, 0.35f, 1.0f);
    drawBox(555,  135, 490, 698, 1.0f, 1.0f, 1.0f, 1.0f, true, false, 0.35f, 0.35f, 0.35f, 1.0f);
    drawBox(1045, 135, 543, 698, 1.0f, 1.0f, 1.0f, 1.0f, true, false, 0.35f, 0.35f, 0.35f, 1.0f);

    // Top Blue Enterprise Banner
    drawBox(640, 838, 320, 46, 0.42f, 0.72f, 0.98f, 1.0f, true, false, 0.2f, 0.4f, 0.65f, 1.5f);
    drawBox(692, 848, 216, 26, 1.0f, 1.0f, 1.0f, 0.95f, false);
    drawCenteredText(800, 856, "Enterprise-LAN-30429394", GLUT_BITMAP_HELVETICA_12, 0.05f, 0.05f, 0.05f);

    // Building Header Boxes (Orange Borders)
    drawBox(352, 770, 185, 52, 0.98f, 0.56f, 0.20f, 1.0f, true, false, 0.6f, 0.3f, 0.05f, 1.3f);
    drawBox(358, 776, 173, 40, 1.0f, 1.0f, 1.0f, 1.0f, false);
    drawText(364, 802, "Office Building (3 Floors)", GLUT_BITMAP_HELVETICA_10);
    drawText(364, 790, "45 Computers", GLUT_BITMAP_HELVETICA_10);
    drawText(364, 779, "6 Printers", GLUT_BITMAP_HELVETICA_10);

    drawBox(1062, 770, 210, 52, 0.98f, 0.56f, 0.20f, 1.0f, true, false, 0.6f, 0.3f, 0.05f, 1.3f);
    drawBox(1068, 776, 198, 40, 1.0f, 1.0f, 1.0f, 1.0f, false);
    drawText(1074, 802, "Administration Building (1 Floor)", GLUT_BITMAP_HELVETICA_10);
    drawText(1074, 790, "15 Computers", GLUT_BITMAP_HELVETICA_10);
    drawText(1074, 779, "4 Printers", GLUT_BITMAP_HELVETICA_10);

    // Office VLAN Boxes (Left)
    float vlanBaseY[4] = {620, 464, 308, 152};
    float offColors[4][3] = {
        {0.99f, 0.97f, 0.98f}, {0.88f, 0.98f, 1.00f},
        {0.98f, 0.98f, 0.98f}, {0.95f, 0.93f, 0.99f}
    };
    std::string offTitles[4] = {"VLAN 10", "VLAN 20", "VLAN 30", "VLAN 40"};
    std::string offNets[4]   = {"NET-192.168.100.0/26", "NET-192.168.100.64/26",
                                "NET-192.168.100.128/26", "NET-192.168.100.192/26"};
    for (int i = 0; i < 4; ++i) {
        drawBox(22, vlanBaseY[i], 310, 142, offColors[i][0], offColors[i][1], offColors[i][2], 0.95f);
        drawText(215, vlanBaseY[i] + 127, offTitles[i], GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.1f);
        drawText(205, vlanBaseY[i] + 115, offNets[i],   GLUT_BITMAP_HELVETICA_10, 0.2f, 0.2f, 0.25f);
    }

    // Admin Coloured VLAN Boxes (Right)
    float admColors[4][3] = {
        {0.84f, 0.98f, 0.84f}, {0.95f, 0.84f, 0.98f},
        {0.99f, 0.98f, 0.82f}, {0.82f, 0.96f, 0.99f}
    };
    std::string admTitles[4] = {"VLAN 80", "VLAN 90", "VLAN 100", "VLAN 110"};
    std::string admNets[4]   = {"NET-192.168.101.128/27", "NET-192.168.101.160/27",
                                "NET-192.168.101.192/27", "NET-192.168.101.224/27"};
    for (int i = 0; i < 4; ++i) {
        drawBox(1268, vlanBaseY[i], 310, 142, admColors[i][0], admColors[i][1], admColors[i][2], 0.95f);
        drawText(1276, vlanBaseY[i] + 127, admTitles[i], GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.1f);
        drawText(1276, vlanBaseY[i] + 115, admNets[i],   GLUT_BITMAP_HELVETICA_10, 0.2f, 0.2f, 0.25f);
    }

    // OSPF Area 10 Pink Dashed Ellipses
    drawEllipse(540, 470, 56, 138, 0.99f, 0.93f, 0.96f, 0.72f, true);
    drawCenteredText(540, 478, "Single-Area OSPF", GLUT_BITMAP_HELVETICA_10);
    drawCenteredText(540, 464, "Area 10", GLUT_BITMAP_HELVETICA_10);
    drawEllipse(1060, 470, 56, 138, 0.96f, 0.89f, 0.96f, 0.72f, true);
    drawCenteredText(1060, 478, "Single-Area OSPF", GLUT_BITMAP_HELVETICA_10);
    drawCenteredText(1060, 464, "Area 10", GLUT_BITMAP_HELVETICA_10);
    drawEllipse(800, 578, 135, 50, 0.99f, 0.94f, 0.96f, 0.65f, true);
    drawCenteredText(800, 586, "Single-Area OSPF", GLUT_BITMAP_HELVETICA_10);
    drawCenteredText(800, 573, "Area 10", GLUT_BITMAP_HELVETICA_10);
    drawCenteredText(800, 556, "192.168.102.88/30", GLUT_BITMAP_HELVETICA_10, 0.15f, 0.15f, 0.15f);

    // ISP Clouds
    drawEllipse(710, 735, 50, 32, isp1Down ? 1.0f : 0.98f, isp1Down ? 0.84f : 0.91f, isp1Down ? 0.84f : 0.94f, 0.85f, true);
    drawEllipse(890, 735, 50, 32, 0.98f, 0.91f, 0.94f, 0.85f, true);

    // IPSec VPN Yellow Tunnel Region (brightens when encrypted traffic crosses)
    float glowBoost = vpnTunnelGlow * 0.22f;
    drawEllipse(800, 480, 142, 24, 1.0f, 0.96f - glowBoost * 0.4f, 0.55f - glowBoost, 0.92f, true,
                0.75f, 0.55f, 0.05f, 1.2f + vpnTunnelGlow * 1.8f);
    drawCenteredText(800, 483, "IPSEC VPN, site-to-site VPN Tunnel", GLUT_BITMAP_HELVETICA_10, 0.12f, 0.10f, 0.0f);
    drawCenteredText(800, 470, "ACL Rule- 110 Extended", GLUT_BITMAP_HELVETICA_10, 0.25f, 0.15f, 0.0f);

    // Server-Side Network (VLAN 70)
    drawBox(665, 185, 270, 215, 0.82f, 0.84f, 0.98f, 0.92f, true, false, 0.35f, 0.38f, 0.65f, 1.3f);
    drawCenteredText(800, 206, "VLAN 70", GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.2f);
    drawCenteredText(800, 193, "192.168.102.64/28", GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.2f);
    drawBox(722, 146, 156, 28, 0.60f, 0.95f, 0.55f, 1.0f, true, false, 0.2f, 0.5f, 0.2f, 1.2f);
    drawBox(726, 150, 148, 20, 1.0f, 1.0f, 1.0f, 1.0f, false);
    drawCenteredText(800, 156, "SERVER-SIDE NETWORK", GLUT_BITMAP_HELVETICA_10, 0.05f, 0.15f, 0.05f);

    // Subnet & PAT+ACL1 Badges
    drawBox(612, 540, 62, 17, 0.30f, 0.92f, 0.96f, 0.95f, true, false, 0.1f, 0.5f, 0.55f);
    drawCenteredText(643, 545, "PAT+ACL1", GLUT_BITMAP_HELVETICA_10, 0.05f, 0.1f, 0.15f);
    drawBox(926, 540, 62, 17, 0.30f, 0.92f, 0.96f, 0.95f, true, false, 0.1f, 0.5f, 0.55f);
    drawCenteredText(957, 545, "PAT+ACL1", GLUT_BITMAP_HELVETICA_10, 0.05f, 0.1f, 0.15f);

    // Point-to-Point Subnet Labels
    drawText(506, 588, "192.168.102.80/30", GLUT_BITMAP_HELVETICA_10, 0.18f, 0.18f, 0.2f);
    drawText(506, 386, "192.168.102.84/30", GLUT_BITMAP_HELVETICA_10, 0.18f, 0.18f, 0.2f);
    drawText(1018, 588, "192.168.102.92/30", GLUT_BITMAP_HELVETICA_10, 0.18f, 0.18f, 0.2f);
    drawText(1018, 386, "192.168.102.96/30", GLUT_BITMAP_HELVETICA_10, 0.18f, 0.18f, 0.2f);
    drawText(608, 650, "195.136.17.0/30",  GLUT_BITMAP_HELVETICA_10, 0.25f, 0.1f, 0.1f);
    drawText(715, 622, "195.136.17.4/30",  GLUT_BITMAP_HELVETICA_10, 0.25f, 0.1f, 0.1f);
    drawText(812, 622, "195.136.17.8/30",  GLUT_BITMAP_HELVETICA_10, 0.25f, 0.1f, 0.1f);
    drawText(902, 650, "195.136.17.12/30", GLUT_BITMAP_HELVETICA_10, 0.25f, 0.1f, 0.1f);
}

// Links Rendering
void drawLinks() {
    for (size_t i = 0; i < links.size(); ++i) {
        const Link& l = links[i];
        const Node& u = nodes[l.u];
        const Node& v = nodes[l.v];
        bool linkFailed = isp1Down && (l.u == ISP1 || l.v == ISP1);

        // Glowing active trail underneath link when packets pass
        if (l.glow > 0.02f && !linkFailed) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(0.15f, 0.78f, 1.0f, l.glow * 0.55f);
            glLineWidth(6.5f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y);
            glVertex2f(v.x, v.y);
            glEnd();
            glDisable(GL_BLEND);
        }
        if (l.type == SERIAL_WAN) {
            if (linkFailed) {
                glEnable(GL_LINE_STIPPLE);
                glLineStipple(2, 0x3333);
                drawSerialLightning(u.x, u.y, v.x, v.y, 0.75f, 0.35f, 0.35f, 1.6f);
                glDisable(GL_LINE_STIPPLE);
            } else {
                drawSerialLightning(u.x, u.y, v.x, v.y, 0.88f, 0.12f, 0.12f, 2.0f);
            }
        } else if (l.type == VPN_TUNNEL) {
            glEnable(GL_LINE_STIPPLE);
            glLineStipple(2, (vpnTunnelGlow > 0.1f) ? 0xF0F0 : 0xAAAA);
            glColor3f(0.85f, 0.55f + vpnTunnelGlow * 0.35f, 0.0f);
            glLineWidth(2.2f + vpnTunnelGlow * 2.0f);
            glBegin(GL_LINES);
            glVertex2f(u.x + 15, u.y - 12);
            glVertex2f(v.x - 15, v.y - 12);
            glEnd();
            glDisable(GL_LINE_STIPPLE);
        } else if (l.type == ETH_CROSS || l.type == WIRELESS) {
            glEnable(GL_LINE_STIPPLE);
            glLineStipple(l.type == WIRELESS ? 1 : 3, l.type == WIRELESS ? 0x5555 : 0xCCCC);
            glColor3f(0.18f, 0.18f, 0.22f);
            glLineWidth(l.type == WIRELESS ? 1.4f : 1.3f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y);
            glVertex2f(v.x, v.y);
            glEnd();
            glDisable(GL_LINE_STIPPLE);
        } else {
            glColor3f(0.12f, 0.12f, 0.14f);
            glLineWidth(1.5f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y);
            glVertex2f(v.x, v.y);
            glEnd();
        }

        // Oriented link status triangles (green up / red down)
        if (l.type != WIRELESS && l.type != VPN_TUNNEL) {
            float dx = v.x - u.x, dy = v.y - u.y;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > 55.0f) {
                dx /= len; dy /= len;
                drawLinkTriangle(u.x + dx * 26.0f, u.y + dy * 26.0f, dx, dy, !linkFailed);
                drawLinkTriangle(v.x - dx * 26.0f, v.y - dy * 26.0f, -dx, -dy, !linkFailed);
            }}}}

// Bottom Dashboard & Live Packet Tracer PDU Table
void drawDashboard() {
    // Dark slate background bar
    drawBox(0, 0, WIN_W, 126, 0.11f, 0.16f, 0.24f, 1.0f, false);

    // Left Control Panel
    drawText(18, 104, "CISCO PACKET TRACER - ENTERPRISE LAN OPENGL SIMULATION", GLUT_BITMAP_HELVETICA_12, 1.0f, 1.0f, 1.0f);
    drawBox(18, 76, 775, 22, 0.17f, 0.24f, 0.35f, 1.0f, true, false, 0.3f, 0.45f, 0.65f);
    drawText(26, 83, liveBanner, GLUT_BITMAP_HELVETICA_12, 0.98f, 0.90f, 0.35f);
    drawText(18, 52, "Scenarios:  [1] ICMP Ping   [2] IPSec VPN Tunnel   [3] DNS + HTTP Server   [4] ISP1 Failover   [5] ACL 110 Drop",
             GLUT_BITMAP_HELVETICA_12, 0.72f, 0.92f, 1.0f);
    drawText(18, 30, "Controls:   [SPACE] Auto-Demo   [F] Toggle ISP1   [P] Pause   [+]/[-] Speed   [C] Clear   [ESC] Quit",
             GLUT_BITMAP_HELVETICA_12, 0.78f, 0.85f, 0.92f);
    std::ostringstream statusSS;
    statusSS << "Auto-Demo: " << (autoDemo ? "ON" : "OFF")
             << "  |  State: " << (isPaused ? "PAUSED" : "RUNNING")
             << "  |  ISP1: " << (isp1Down ? "DOWN (Backup Active)" : "UP")
             << "  |  Speed: " << std::fixed << std::setprecision(1) << speedMultiplier << "x"
             << "  |  In-Flight PDUs: " << packets.size();
    drawText(18, 10, statusSS.str(), GLUT_BITMAP_HELVETICA_10, 0.65f, 0.95f, 0.65f);

    // Right Live PDU Event List Table
    drawBox(815, 8, 770, 110, 0.97f, 0.98f, 0.99f, 1.0f, true, false, 0.35f, 0.45f, 0.58f, 1.4f);
    drawBox(815, 96, 770, 22, 0.84f, 0.89f, 0.95f, 1.0f, true, false, 0.55f, 0.62f, 0.72f);
    drawText(825,  103, "Last Status",  GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.15f);
    drawText(925,  103, "Source",       GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.15f);
    drawText(1070, 103, "Destination",  GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.15f);
    drawText(1235, 103, "Protocol",     GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.15f);
    drawText(1345, 103, "Color",        GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.15f);
    drawText(1415, 103, "Time(sec)",    GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.15f);
    int maxShow = 5;
    int startIdx = std::max(0, (int)pduLog.size() - maxShow);
    for (int i = startIdx; i < (int)pduLog.size(); ++i) {
        int row = i - startIdx;
        float ry = 80.0f - row * 16.5f;
        const PDUEntry& e = pduLog[i];
        float sr = 0.1f, sg = 0.45f, sb = 0.1f;
        if (e.status == "In Progress")  { sr = 0.1f; sg = 0.35f; sb = 0.75f; }
        if (e.status == "Failed (ACL)") { sr = 0.85f; sg = 0.1f; sb = 0.1f; }
        drawText(825,  ry, e.status, GLUT_BITMAP_HELVETICA_10, sr, sg, sb);
        drawText(925,  ry, e.src,    GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.1f);
        drawText(1070, ry, e.dst,    GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.1f);
        drawText(1235, ry, e.type,   GLUT_BITMAP_HELVETICA_10, 0.1f, 0.1f, 0.1f);
        drawBox(1352, ry - 1, 14, 10, e.r, e.g, e.b, 1.0f, true, false, 0.2f, 0.2f, 0.2f, 0.8f);
        std::ostringstream tss;
        tss << std::fixed << std::setprecision(3) << e.elapsedSec;
        drawText(1415, ry, tss.str(), GLUT_BITMAP_HELVETICA_10, 0.15f, 0.15f, 0.15f);
    }}

// Main Display & Update Loop
void display() {
    glClearColor(0.95f, 0.96f, 0.98f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    drawTopologyZones();
    drawLinks();

    // Drawing Nodes
    for (int i = 0; i < NODE_COUNT; ++i) {
        drawNodeIcon(nodes[i]);
    }

    // Drawing Pulse / Drop Effects
    for (size_t i = 0; i < pulses.size(); ++i) {
        const PulseEffect& pe = pulses[i];
        drawCircleOutline(pe.x, pe.y, pe.radius, pe.r, pe.g, pe.b, pe.alpha, 2.4f);
        if (pe.isDropX) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(pe.r, pe.g, pe.b, pe.alpha);
            glLineWidth(3.0f);
            glBegin(GL_LINES);
            glVertex2f(pe.x - 14, pe.y - 14); glVertex2f(pe.x + 14, pe.y + 14);
            glVertex2f(pe.x - 14, pe.y + 14); glVertex2f(pe.x + 14, pe.y - 14);
            glEnd();
            glDisable(GL_BLEND);
        }
        if (!pe.caption.empty()) {
            drawCenteredText(pe.x, pe.y + pe.radius + 6, pe.caption, GLUT_BITMAP_HELVETICA_12, pe.r, pe.g, pe.b);
        }}

    // Drawing Active Packets
    for (size_t i = 0; i < packets.size(); ++i) {
        if (packets[i].active) drawPacket(packets[i]);
    }
    drawDashboard();
    glutSwapBuffers();
}
void update(int value) {
    if (!isPaused) {
        float dt = 0.016f;
        simTime += dt;

        // Decay link glow & VPN glow
        for (size_t i = 0; i < links.size(); ++i) {
            links[i].glow = std::max(0.0f, links[i].glow - 0.015f);
        }
        vpnTunnelGlow = std::max(0.0f, vpnTunnelGlow - 0.02f);

        // Advance PDU timers
        for (size_t i = 0; i < pduLog.size(); ++i) {
            if (!pduLog[i].finished) pduLog[i].elapsedSec += dt * speedMultiplier;
        }

        // Update Pulses
        for (int i = (int)pulses.size() - 1; i >= 0; --i) {
            pulses[i].radius += 1.25f;
            pulses[i].alpha -= 0.025f;
            if (pulses[i].alpha <= 0.0f || pulses[i].radius >= pulses[i].maxRadius) {
                pulses.erase(pulses.begin() + i);
            }
        }

        // Advance Active Packets
        std::vector<Packet> newlySpawned;
        for (size_t i = 0; i < packets.size(); ++i) {
            Packet& p = packets[i];
            if (!p.active) continue;
            int u = p.path[p.currentHop];
            int v = p.path[p.currentHop + 1];

            // Keep active link glowing & brighten VPN tunnel when ESP crosses
            highlightLink(u, v);
            if (p.vpnCapable && ((u == HQ_ROUTER && v == BR_ROUTER) || (u == BR_ROUTER && v == HQ_ROUTER))) {
                vpnTunnelGlow = 1.0f;
            }
            p.progress += p.speed * speedMultiplier;
            if (p.progress >= 1.0f) {
                p.progress = 0.0f;
                p.currentHop++;
                const Node& arrived = nodes[v];
                bool isAP = (arrived.type == AP);
                spawnPulse(arrived.x, arrived.y, p.r, p.g, p.b, isAP ? 38.0f : 24.0f);

                // Reached final node of current leg
                if (p.currentHop >= (int)p.path.size() - 1) {
                    p.active = false;
                    if (p.dropAtEnd) {
                        spawnPulse(arrived.x, arrived.y, 0.95f, 0.12f, 0.12f, 46.0f, true, "DROPPED (ACL 110)");
                        if (p.pduLogIdx >= 0 && p.pduLogIdx < (int)pduLog.size()) {
                            pduLog[p.pduLogIdx].status = "Failed (ACL)";
                            pduLog[p.pduLogIdx].finished = true;
                        }
                    } else if (p.scenarioTag == "ICMP_REQ") {
                        std::vector<int> rev(p.path.rbegin(), p.path.rend());
                        newlySpawned.push_back({rev, 0, 0.0f, p.speed, 0.05f, 0.68f, 0.42f,
                                                "ICMP Echo Reply", "DONE", p.pduLogIdx, true, false, false});
                    } else if (p.scenarioTag == "VPN_REQ") {
                        std::vector<int> rev(p.path.rbegin(), p.path.rend());
                        newlySpawned.push_back({rev, 0, 0.0f, p.speed, 0.92f, 0.62f, 0.08f,
                                                "VPN ACK", "DONE", p.pduLogIdx, true, true, false});
                    } else if (p.scenarioTag == "DNS_QRY") {
                        std::vector<int> rev(p.path.rbegin(), p.path.rend());
                        newlySpawned.push_back({rev, 0, 0.0f, p.speed, 0.68f, 0.32f, 0.92f,
                                                "DNS Reply (IP)", "DNS_REP", p.pduLogIdx, true, false, false});
                    } else if (p.scenarioTag == "DNS_REP") {
                        liveBanner = "Scenario 3: Stage 2/2 - DNS resolved! Laptop 5 sending HTTP GET to Web Server";
                        std::vector<int> webPath = {LAP5, AP5, SW5, ADM_ML1, BR_ROUTER, HQ_ROUTER, SSS_SW, SRV_WEB};
                        newlySpawned.push_back({webPath, 0, 0.0f, 0.025f, 0.10f, 0.48f, 0.96f,
                                                "HTTP GET", "HTTP_GET", p.pduLogIdx, true, false, false});
                    } else if (p.scenarioTag == "HTTP_GET") {
                        std::vector<int> rev(p.path.rbegin(), p.path.rend());
                        newlySpawned.push_back({rev, 0, 0.0f, 0.025f, 0.05f, 0.72f, 0.82f,
                                                "HTTP 200 OK", "DONE", p.pduLogIdx, true, false, false});
                    } else if (p.scenarioTag == "FAIL_REQ") {
                        std::vector<int> rev(p.path.rbegin(), p.path.rend());
                        newlySpawned.push_back({rev, 0, 0.0f, p.speed, 0.08f, 0.55f, 0.88f,
                                                "Failover ACK", "DONE", p.pduLogIdx, true, false, false});
                    } else {
                        if (p.pduLogIdx >= 0 && p.pduLogIdx < (int)pduLog.size()) {
                            pduLog[p.pduLogIdx].status = "Successful";
                            pduLog[p.pduLogIdx].finished = true;
                        }}}}}

        // Remove completed packets & push chained replies
        for (int i = (int)packets.size() - 1; i >= 0; --i) {
            if (!packets[i].active) packets.erase(packets.begin() + i);
        }
        for (size_t i = 0; i < newlySpawned.size(); ++i) {
            packets.push_back(newlySpawned[i]);
        }

        // Auto-Demo cycles cleanly through all 5 scenarios
        static int autoStep = 0;
        static float idleTimer = 0.0f;
        if (autoDemo && packets.empty()) {
            idleTimer += dt;
            if (idleTimer >= 1.2f) {
                idleTimer = 0.0f;
                int s = autoStep % 5;
                autoStep++;
                if (s == 0) { isp1Down = false; triggerScenario1_ICMP(); }
                else if (s == 1) { triggerScenario2_VPN(); }
                else if (s == 2) { triggerScenario3_ServerFlow(); }
                else if (s == 3) { triggerScenario4_Failover(); }
                else             { triggerScenario5_ACLDrop(); }}}}
    glutPostRedisplay();
    glutTimerFunc(16, update, 0);
}

// Input & Window Handlers
void keyboard(unsigned char key, int x, int y) {
    switch (key) {
        case '1': autoDemo = false; triggerScenario1_ICMP(); break;
        case '2': autoDemo = false; triggerScenario2_VPN(); break;
        case '3': autoDemo = false; triggerScenario3_ServerFlow(); break;
        case '4': autoDemo = false; triggerScenario4_Failover(); break;
        case '5': autoDemo = false; triggerScenario5_ACLDrop(); break;
        case 'f': case 'F':
            isp1Down = !isp1Down;
            liveBanner = isp1Down
                ? "Manual Fault Injected: MAIN ISP1 is DOWN (OSPF using BACKUP ISP2)"
                : "MAIN ISP1 Restored: Primary WAN link is UP";
            break;
        case ' ':
            autoDemo = !autoDemo;
            liveBanner = autoDemo ? "Auto-Demo Mode ENABLED (cycling all 5 scenarios)" : "Auto-Demo Mode OFF";
            break;
        case 'p': case 'P': isPaused = !isPaused; break;
        case '+': case '=': speedMultiplier = std::min(2.5f, speedMultiplier + 0.2f); break;
        case '-': case '_': speedMultiplier = std::max(0.4f, speedMultiplier - 0.2f); break;
        case 'c': case 'C':
            packets.clear();
            pulses.clear();
            pduLog.clear();
            isp1Down = false;
            liveBanner = "Cleared all packets and reset topology state";
            break;
        case 27: exit(0); break;}}
void reshape(int w, int h) {
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW);
}
int main(int argc, char** argv) {
    srand((unsigned int)time(0));
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIN_W, WIN_H);
    glutCreateWindow("Enterprise-LAN-30429394 - Cisco Packet Tracer OpenGL Simulation");
    initTopology();
    triggerScenario1_ICMP(); // Start immediately with Scenario 1
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, update, 0);
    glutMainLoop();
    return 0;}
