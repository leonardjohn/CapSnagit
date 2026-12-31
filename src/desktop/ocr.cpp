#include "desktop/ocr.hpp"
#include "core/workspace.hpp"
#include <QRegularExpression>
#include <QStringDecoder>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <utility>
namespace capsnag {
namespace {
bool sameLine(const OcrWord& a,const OcrWord& b){
    return a.block==b.block&&a.paragraph==b.paragraph&&a.line==b.line;
}
bool validBox(QRect box,QSize size){
    return box.width()>0&&box.height()>0&&box.x()>=0&&box.y()>=0&&
        box.width()<=size.width()&&box.height()<=size.height()&&
        box.x()<=size.width()-box.width()&&box.y()<=size.height()-box.height();
}
bool validWord(const OcrWord& w,QSize size){
    return w.block>0&&w.paragraph>0&&w.line>0&&w.word>0&&validBox(w.box,size)&&
        std::isfinite(w.confidence)&&w.confidence>=0&&w.confidence<=100&&
        !w.text.trimmed().isEmpty()&&w.text.size()<=maxOcrWordChars&&
        !w.text.contains(QChar(u'\0'))&&!w.text.contains(QChar(u'\n'))&&!w.text.contains(QChar(u'\r'))&&!w.text.contains(QChar(u'\t'));
}
QString digitsOnly(const QString& input){
    QString digits;
    for(auto c:input)if(c>=QChar(u'0')&&c<=QChar(u'9'))digits+=c;
    return digits;
}
bool luhn(const QString& digits){
    if(digits.size()<13||digits.size()>19)return false;
    int sum=0;bool doubled=false;
    for(qsizetype i=digits.size();i>0;--i){int n=digits[i-1].digitValue();if(n<0)return false;
        if(doubled){n*=2;if(n>9)n-=9;}sum+=n;doubled=!doubled;}
    return sum%10==0&&!std::all_of(digits.begin(),digits.end(),[&](QChar c){return c==digits.front();});
}
bool validIban(const QString& value){
    QString normalized;normalized.reserve(value.size());
    for(const QChar ch:value){
        if(ch==QChar(u' ')||ch==QChar(u'-'))continue;
        const auto c=ch.toUpper();
        if((c>=QChar(u'0')&&c<=QChar(u'9'))||(c>=QChar(u'A')&&c<=QChar(u'Z')))normalized+=c;
        else return false;
    }
    if(normalized.size()<15||normalized.size()>34||
       normalized[0]<QChar(u'A')||normalized[0]>QChar(u'Z')||
       normalized[1]<QChar(u'A')||normalized[1]>QChar(u'Z')||
       normalized[2]<QChar(u'0')||normalized[2]>QChar(u'9')||
       normalized[3]<QChar(u'0')||normalized[3]>QChar(u'9'))return false;
    const auto rearranged=normalized.mid(4)+normalized.left(4);
    int remainder=0;
    for(const QChar c:rearranged){
        if(c>=QChar(u'0')&&c<=QChar(u'9'))remainder=(remainder*10+c.digitValue())%97;
        else{
            const int numericValue=int(c.unicode()-QChar(u'A').unicode())+10;
            remainder=(remainder*10+numericValue/10)%97;
            remainder=(remainder*10+numericValue%10)%97;
        }
    }
    return remainder==1;
}
}
bool validOcrLanguage(const QString& language){
    static const QRegularExpression pattern(QStringLiteral("\\A[A-Za-z0-9_]{1,24}(\\+[A-Za-z0-9_]{1,24}){0,3}\\z"));
    return pattern.match(language).hasMatch();
}
bool parseOcrTsv(const QByteArray& tsv,QSize imageSize,std::vector<OcrWord>& words,QString& error){
    error.clear();
    const auto invalid=[&]{error=QStringLiteral("Invalid, oversized or unsupported local OCR result.");return false;};
    if(tsv.isEmpty()||tsv.size()>maxOcrBytes||!acceptableDimensions(imageSize.width(),imageSize.height()))return invalid();
    QStringDecoder decoder(QStringDecoder::Utf8);
    QString decoded=decoder(tsv);if(decoder.hasError())return invalid();
    if(decoded.startsWith(QChar(u'\ufeff')))decoded.remove(0,1);
    const auto rows=decoded.split(QChar(u'\n'));
    if(rows.size()>16384||rows.isEmpty())return invalid();
    const auto lineWithoutCr=[](QString row){if(row.endsWith(QChar(u'\r')))row.chop(1);return row;};
    if(lineWithoutCr(rows.first())!=QStringLiteral("level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\tleft\ttop\twidth\theight\tconf\ttext"))return invalid();
    std::vector<OcrWord> parsed;
    for(qsizetype i=1;i<rows.size();++i){
        auto row=lineWithoutCr(rows[i]);if(row.isEmpty()){if(i==rows.size()-1)continue;return invalid();}
        const auto fields=row.split(QChar(u'\t'));if(fields.size()!=12)return invalid();
        bool ok=false;const int level=fields[0].toInt(&ok);
        if(!ok||level<1||level>5)return invalid();
        if(level!=5)continue;
        int nums[9]; // page, block, paragraph, line, word, x, y, width, height
        for(int k=0;k<9;++k){nums[k]=fields[k+1].toInt(&ok);if(!ok||nums[k]<0)return invalid();}
        if(nums[0]!=1||nums[7]<=0||nums[8]<=0||nums[7]>imageSize.width()||nums[8]>imageSize.height()||
           nums[5]>imageSize.width()-nums[7]||nums[6]>imageSize.height()-nums[8])return invalid();
        const double confidence=fields[10].toDouble(&ok);
        if(!ok||!std::isfinite(confidence)||confidence<0||confidence>100)return invalid();
        OcrWord word{nums[1],nums[2],nums[3],nums[4],QRect(nums[5],nums[6],nums[7],nums[8]),confidence,fields[11].trimmed()};
        if(!validWord(word,imageSize)||parsed.size()>=maxOcrWords)return invalid();
        parsed.push_back(std::move(word));
    }
    words=std::move(parsed);return true;
}
QString ocrPlainText(const std::vector<OcrWord>& words){
    QString text;
    for(std::size_t i=0;i<words.size();++i){
        if(i)text+=sameLine(words[i-1],words[i])?QChar(u' '):QChar(u'\n');
        text+=words[i].text;
    }
    return text;
}
QRect paddedOcrBox(QRect box,QSize imageSize){
    if(!validBox(box,imageSize))return {};
    return box.adjusted(-2,-2,2,2).intersected(QRect(QPoint(0,0),imageSize));
}
bool findLiteralOcrMatches(const std::vector<OcrWord>& words,QSize imageSize,const QString& query,bool caseSensitive,
                           std::vector<SensitiveMatch>& matches,QString& error){
    error.clear();
    if(query.size()>256||query.trimmed().isEmpty()||query.contains(QChar(u'\0'))||query.contains(QChar(u'\n'))||
       query.contains(QChar(u'\r'))||query.contains(QChar(u'\t'))){
        error=QStringLiteral("Enter a single-line literal phrase of 1–256 characters.");return false;
    }
    if(!acceptableDimensions(imageSize.width(),imageSize.height())||words.size()>maxOcrWords||
       !std::all_of(words.begin(),words.end(),[&](const OcrWord& w){return validWord(w,imageSize);})){
        error=QStringLiteral("Invalid OCR word geometry.");return false;
    }
    const auto needle=query.trimmed();
    const auto sensitivity=caseSensitive?Qt::CaseSensitive:Qt::CaseInsensitive;
    std::vector<SensitiveMatch> result;
    int occurrences=0;
    for(std::size_t first=0;first<words.size();){
        std::size_t last=first+1;
        while(last<words.size()&&sameLine(words[first],words[last]))++last;
        QString line;std::vector<std::pair<qsizetype,qsizetype>> spans;spans.reserve(last-first);
        for(std::size_t i=first;i<last;++i){
            if(i!=first)line+=QChar(u' ');
            const auto begin=line.size();line+=words[i].text;spans.emplace_back(begin,line.size());
            if(line.size()>65536){error=QStringLiteral("Recognized line exceeds the safe search length.");return false;}
        }
        for(qsizetype pos=line.indexOf(needle,0,sensitivity);pos>=0;pos=line.indexOf(needle,pos+1,sensitivity)){
            if(++occurrences>8192){
                error=QStringLiteral("Too many literal occurrences. Enter a more specific phrase.");return false;
            }
            const auto end=pos+needle.size();
            auto it=std::upper_bound(spans.begin(),spans.end(),pos,[](qsizetype offset,const auto& span){return offset<span.second;});
            QRect box;double confidence=100;bool any=false;
            for(;it!=spans.end()&&it->first<end;++it){
                const auto& w=words[first+std::size_t(it-spans.begin())];
                box=any?box.united(w.box):w.box;confidence=std::min(confidence,w.confidence);any=true;
            }
            if(!any)continue;
            box=paddedOcrBox(box,imageSize);
            if(!box.isValid()||std::any_of(result.begin(),result.end(),[&](const SensitiveMatch& m){return m.box==box;}))continue;
            if(result.size()>=maxOcrMatches){
                error=QStringLiteral("Too many distinct match regions. Enter a more specific phrase.");return false;
            }
            result.push_back({QStringLiteral("Literal text"),box,confidence,line.mid(pos,needle.size())});
        }
        first=last;
    }
    matches=std::move(result);return true;
}
bool findSensitiveMatches(const std::vector<OcrWord>& words,QSize imageSize,std::vector<SensitiveMatch>& matches,QString& error){
    error.clear();
    if(!acceptableDimensions(imageSize.width(),imageSize.height())||words.size()>maxOcrWords||
       !std::all_of(words.begin(),words.end(),[&](const OcrWord& w){return validWord(w,imageSize);})){
        error=QStringLiteral("Invalid OCR word geometry.");return false;
    }
    // Conservative heuristic candidates. No automatic redaction; word-level bounding
    // boxes are deliberately expanded slightly, and the user must review every match.
    static const QRegularExpression email(QStringLiteral(R"((?<![A-Za-z0-9._%+-])[A-Za-z0-9._%+-]{1,64}@[A-Za-z0-9.-]{1,253}\.[A-Za-z]{2,63}(?![A-Za-z0-9.-]))"));
    static const QRegularExpression card(QStringLiteral(R"((?<!\d)(?:\d[ -]?){12,18}\d(?!\d))"));
    static const QRegularExpression phone(QStringLiteral(R"((?<![A-Za-z0-9])(?:\+?\d[\d(). -]{5,20}\d)(?![A-Za-z0-9]))"));
    static const QRegularExpression secret(QStringLiteral(R"((?:api[_ -]?key|access[_ -]?token|token|password|secret|bearer)\s*(?:[:=]\s*|\s+)([^\s,;]{8,128}))"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression ssn(QStringLiteral(R"((?<!\d)(?!000|666|9\d\d)\d{3}[- ](?!00)\d{2}[- ](?!0000)\d{4}(?!\d))"));
    static const QRegularExpression iban(QStringLiteral(R"((?<![A-Z0-9])([A-Z]{2}\d{2}(?:[ -]?[A-Z0-9]){11,30})(?![A-Z0-9]))"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression githubToken(QStringLiteral(R"((?<![A-Za-z0-9_])(?:gh[pousr]_[A-Za-z0-9]{20,255}|github_pat_[A-Za-z0-9_]{20,255})(?![A-Za-z0-9_]))"));
    static const QRegularExpression awsKey(QStringLiteral(R"((?<![A-Z0-9])(?:AKIA|ASIA)[A-Z0-9]{16}(?![A-Z0-9]))"));
    static const QRegularExpression googleKey(QStringLiteral(R"((?<![A-Za-z0-9])AIza[0-9A-Za-z_-]{35}(?![A-Za-z0-9_-]))"));
    static const QRegularExpression stripeKey(QStringLiteral(R"((?<![A-Za-z0-9])sk_live_[A-Za-z0-9]{20,}(?![A-Za-z0-9]))"));
    static const QRegularExpression jwt(QStringLiteral(R"((?<![A-Za-z0-9_-])eyJ[A-Za-z0-9_-]{10,}\.[A-Za-z0-9_-]{10,}\.[A-Za-z0-9_-]{10,}(?![A-Za-z0-9_-]))"));
    static const QRegularExpression privateKey(QStringLiteral(R"(BEGIN\s+(?:(?:RSA|EC|OPENSSH|DSA)\s+)?PRIVATE\s+KEY)"),QRegularExpression::CaseInsensitiveOption);
    std::vector<SensitiveMatch> result;
    for(std::size_t first=0;first<words.size();){
        std::size_t last=first+1;
        while(last<words.size()&&sameLine(words[first],words[last]))++last;
        QString line;
        std::vector<std::pair<qsizetype,qsizetype>> spans;
        spans.reserve(last-first);
        for(std::size_t i=first;i<last;++i){
            if(i!=first)line+=QChar(u' ');
            const auto begin=line.size();line+=words[i].text;spans.emplace_back(begin,line.size());
        }
        // Avoid unusually large individual lines; OCR itself remains reviewable.
        if(line.size()>65536){error=QStringLiteral("A recognized line is too long for safe pattern review.");return false;}
        auto append=[&](const QString& kind,qsizetype begin,qsizetype end){
            if(begin<0||end<=begin||end>line.size())return true;
            QRect box;double confidence=100;bool any=false;
            for(std::size_t i=0;i<spans.size();++i)if(spans[i].first<end&&spans[i].second>begin){
                const auto& w=words[first+i];box=any?box.united(w.box):w.box;confidence=std::min(confidence,w.confidence);any=true;}
            if(!any)return true;
            box=paddedOcrBox(box,imageSize);if(!box.isValid())return true;
            // Earlier, higher-specificity matches win for identical boxes; retain other regions.
            if(std::any_of(result.begin(),result.end(),[&](const SensitiveMatch& m){return m.box==box;}))return true;
            if(result.size()>=maxOcrMatches)return false;
            result.push_back({kind,box,confidence,line.mid(begin,end-begin)});return true;
        };
        auto run=[&](const QRegularExpression& re,const QString& kind,int capture,int filter){
            auto it=re.globalMatch(line);
            while(it.hasNext()){
                const auto m=it.next();const auto value=m.captured(capture);const auto digits=digitsOnly(value);
                if(filter==1&&!luhn(digits))continue;
                if(filter==2&&(digits.size()<7||digits.size()>15||luhn(digits)))continue;
                if(!append(kind,m.capturedStart(capture),m.capturedEnd(capture)))return false;
            }return true;
        };
        auto runIban=[&]{
            auto it=iban.globalMatch(line);
            while(it.hasNext()){
                const auto m=it.next();const auto value=m.captured(1);
                if(!validIban(value))continue;
                if(!append(QStringLiteral("Possible IBAN"),m.capturedStart(1),m.capturedEnd(1)))return false;
            }
            return true;
        };
        if(!run(email,QStringLiteral("Email"),0,0)||!run(card,QStringLiteral("Possible card number"),0,1)||
           !run(ssn,QStringLiteral("Possible SSN"),0,0)||!runIban()||
           !run(secret,QStringLiteral("Labeled secret"),1,0)||
           !run(githubToken,QStringLiteral("GitHub token"),0,0)||
           !run(awsKey,QStringLiteral("AWS access key ID"),0,0)||
           !run(googleKey,QStringLiteral("Google API key"),0,0)||
           !run(stripeKey,QStringLiteral("Stripe live secret key"),0,0)||
           !run(jwt,QStringLiteral("JWT-like token"),0,0)||
           !run(privateKey,QStringLiteral("Private-key header"),0,0)||
           !run(phone,QStringLiteral("Possible phone number"),0,2)){
            error=QStringLiteral("Too many possible matches. Review the words manually.");return false;
        }
        first=last;
    }
    matches=std::move(result);return true;
}
}
