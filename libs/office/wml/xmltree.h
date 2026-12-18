#pragma once
// A light tree of one XML part, for the word processor's documents. It is made to read parts that can be large (a document of
// thousands of pages has millions of nodes) and to hand back any element exactly as it was written: every element knows its place
// in the bytes it was read from, so what a reader doesn't understand is kept as a slice of those bytes and written back unchanged.
//
// The tree holds the bytes and, for each element, its name, its namespace, its attributes' places, its children, and its place in
// the bytes; text is read from the bytes when asked for. A document of 2,000,000 elements takes about 150 MB, against the 2 GB
// that the same file takes as a DOM.
//
// What a part may hold is limited: more than kMaxTreeBytes, kMaxTreeNodes elements, or kMaxTreeAttributes attributes, more than
// kMaxAttributesPerElement attributes on one element, or nesting past kMaxXmlDepth (office/xml.h has the last two) is refused, as is a
// DOCTYPE (so no entity is ever defined or loaded) or XML that is not well formed. Nothing here recurses. Real files, measured in 1,795
// .docx files of public collections: word/document.xml is 55 KB in the middle, 4 MB for 99 of 100, and 20.6 MB at the most, with
// 736,000 elements and 840,000 attributes, and the eight largest are nested 25 deep at the most. Each limit is more than 10 times the
// most, and bounds the tree at about a gigabyte (64 bytes an element, 24 an attribute).

#include "core/export.h"

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QString>
#include <QVector>

namespace jp::office::wml {

// The namespaces the tree knows by number; the transitional and the strict forms of each are one. Any other namespace has a number
// of 3 or more.
enum : int { NsNone = 0, NsW = 1, NsR = 2 };

// The limits of what a part may hold (see above).
constexpr qint64 kMaxTreeBytes = qint64(256) << 20;
constexpr qint64 kMaxTreeNodes = 8000000;
constexpr qint64 kMaxTreeAttributes = 10000000;

// How many times a reader moved from an element to its first child or its next sibling on this thread since it began: a count for tests of cost, in which reading in step with the
// size of a part takes a few steps for each element, and the square of them is what a scan of all that came before each would take.
inline thread_local qint64 g_treeSteps = 0;   // (library-only: see treeStepsForTest)
// (out of line: an inline variable is a copy of its own in each program and in the library on Windows, and the reading is done in the library)
JO_COMMON_EXPORT qint64 treeStepsForTest();

class XmlTree {
public:
    // False, with a message, when the part is refused. The tree is empty then.
    bool parse(const QByteArray &xml, QString *error = nullptr);

    int root() const { return m_root; }
    int count() const { return int(m_nodes.size()); }
    int parent(int n) const { return m_nodes[n].parent; }
    int firstChild(int n) const { ++g_treeSteps; return m_nodes[n].first; }
    int next(int n) const { ++g_treeSteps; return m_nodes[n].next; }

    // The element is `local` in the namespace (the word processing one by default).
    bool is(int n, const char *local, int ns = NsW) const;
    QByteArray localName(int n) const;
    int ns(int n) const { return m_nodes[n].ns; }
    // The first child element with that name, or -1.
    int child(int n, const char *local, int ns = NsW) const;

    // An attribute by its local name: in the word processing namespace (or none, as some tools write it) unless `ns` says another.
    bool has(int n, const char *local, int ns = NsW) const;
    QString attr(int n, const char *local, int ns = NsW) const;
    // An attribute by its local name in whatever namespace it has (VML's o: and v: ones), or the empty string.
    QString attrAny(int n, const char *local) const;
    // w:val, the usual one.
    QString val(int n) const { return attr(n, "val"); }
    // Every attribute of an element that is not named in `known` (local names), as ` name="value"` text exactly as written, for
    // attributes a reader keeps without understanding, with the namespaces the element declares itself first (what its prefixes
    // may be bound by).
    QByteArray otherAttributes(int n, const QVector<const char *> &known) const;

    // The text of an element: its character data (entities decoded, CDATA included), the elements inside it flattened away.
    QString text(int n) const;
    // The character data of `parent` that lies after its child `after` and before the next child (after = -1: before its first child), decoded as text() does: for mixed content,
    // where the text between the elements matters.
    QString textAfter(int parent, int after) const;
    // The number this tree gave a namespace (by its URI), or -1 if no element or attribute of it was read.
    int namespaceId(const QByteArray &uri) const;
    // Every attribute of an element, in order: its namespace number, its local name, and its value decoded.
    struct AttributeView {
        int ns = 0;
        QByteArray local;
        QString value;
    };
    QVector<AttributeView> attributes(int n) const;

    // The element as written, from its start tag to its end tag, made whole: a prefix that an element outside the root declared is
    // declared again on it, so the slice reads the same wherever it is put under the root's declarations.
    QByteArray raw(int n) const;
    // Its start tag alone (so too made whole) and its end tag alone; the end tag is empty for an element written as `<x/>`.
    QByteArray startTag(int n) const;
    QByteArray endTag(int n) const;
    // Everything between the start tag and the end tag, as written.
    QByteArray inner(int n) const;
    bool isEmptyElement(int n) const { return m_nodes[n].innerBegin == m_nodes[n].end; }
    // Where the element is in source(): from the start of its start tag to just after its end tag.
    qsizetype sourceBegin(int n) const { return m_nodes[n].begin; }
    qsizetype sourceEnd(int n) const { return m_nodes[n].end; }

    // The namespace declarations in scope at an element, its own and those of every element above it (the root's too), as ` xmlns:p="uri"` text, for a slice that is read as a
    // document of its own (inner() has no start tag, and the root's declarations are what a slice taken out of the tree has not): the nearest binding of each prefix, and not a
    // prefix of `skip` (the ones the text that is put before them declares already: a prefix declared twice on one element is not XML).
    QByteArray declarationsInScope(int n, const QSet<QByteArray> &skip) const;
    // The prefixes the ` xmlns:p="..."` declarations in a piece of text declare.
    static QSet<QByteArray> declaredPrefixes(const QByteArray &declarations);
    // Declarations, as a placeholder namespace for each, of the prefixes that the markup uses (in a tag or an attribute) and that neither `declared` nor the markup itself declares: a
    // slice kept as written that uses a prefix its own part declared on a root is read with them, and what is in them is not understood, instead of the whole slice being refused.
    static QByteArray placeholderDeclarations(const QByteArray &markup, const QSet<QByteArray> &declared);

    // The bytes it was read from.
    const QByteArray &source() const { return m_src; }

private:
    struct Attr {
        int ns = 0, name = 0;
        quint32 begin = 0, end = 0;     // the value, without its quotes
        quint32 nameBegin = 0, nameEnd = 0;   // the name as written
    };
    struct Decl {
        int prefix = 0, ns = 0;         // the prefix's name (0: the default namespace)
        quint32 begin = 0, end = 0;     // the URI as written
    };
    struct Node {
        int parent = -1, first = -1, last = -1, next = -1;
        int ns = 0, name = 0;
        quint32 attrBegin = 0, attrCount = 0;
        quint32 declBegin = 0, declCount = 0;
        quint32 begin = 0, end = 0;               // the whole element
        quint32 innerBegin = 0, innerEnd = 0;     // between its tags
        quint32 nameBegin = 0, nameEnd = 0;       // its name as written (with prefix)
    };

    void clear();
    QString textRange(quint32 begin, quint32 end) const;
    int intern(const QByteArray &name);
    int internUri(const QByteArray &uri);
    QString decode(quint32 begin, quint32 end) const;
    QByteArray withDeclarations(int n, quint32 from, quint32 to) const;   // [from, to) of the source, the start tag at its front

    QByteArray m_src;
    int m_root = -1;
    QVector<Node> m_nodes;
    QVector<Attr> m_attrs;
    QVector<Decl> m_decls;
    QVector<QByteArray> m_names;
    QHash<QByteArray, int> m_nameIndex;
    QHash<QByteArray, int> m_uriIndex;
    int m_uriCount = 3;
};

// The text of an attribute or character data with its entities decoded (&lt; &gt; &amp; &quot; &apos; &#N; &#xN;).
QString decodeXmlText(const char *s, quint32 n);
// Text made fit to write into XML character data or an attribute value (& < > and, for an attribute, the quotes).
QByteArray escapeXml(const QString &text, bool attribute = false);

} // namespace jp::office::wml
