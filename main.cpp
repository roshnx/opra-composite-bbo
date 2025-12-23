// C++ implementation below
#include <vector>
#include <iostream>
#include <cassert>
#include <limits> 
#include <random>
#include <tuple>

using std::vector;
using std::cout;
using std::endl;

// Integer-based representation
// typedef uint32_t opt_price_t; For prices up to 4.2M with 3 decimal places in fixed point
// typedef uint32_t opt_volume_t;
// typedef uint32_t exg_mask_t; Macro for exchange mask

// Price constants
// constexpr int PRICE_DECIMAL_PLACES = 3;
// constexpr int PRICE_MULTIPLIER = 1000; 10^PRICE_DECIMAL_PLACES

// Example usage
// int32_t price = 100500; Represents $100.500

// Integer arithmetic is deterministic (no floating point rounding errors)
// Faster computations than floating point
// Lesser memory usage than double

typedef double opt_price_t;
typedef unsigned int opt_volume_t;

// constexpr size_t NUM_OPRA_EXCHANGES = 18;  // Hardcoded value


enum class OPRAExg : char
{
	AMEX,
	BOX,
	CBOE,
	EMLD,
	EDGX,
	GEM,
	ISE,
	MRCY,
	MIAX,
	ARCA,
	MPRL,
	NSDQ,
	SPHR,
	OMX,
	C2,
	PHLX,
	BATS,
	MEMX,
	PLACE_HOLDER
};

int ExgBit(OPRAExg exgName)
{
    return static_cast<int>(exgName);   
}

struct OptQuoteMsg
{
		OPRAExg ExgName;
		//ms_type TimeOfReport;
		opt_price_t ExgBid;
		opt_price_t ExgAsk;
		opt_volume_t ExgBidSize;
		opt_volume_t ExgAskSize;
		OptQuoteMsg(){}
};

struct OptCompPrice
{
    opt_volume_t size;
    opt_price_t price;
    int exgMask;


	inline void SetExg(int mask)
	{
        exgMask = mask;
	}

	inline void addExg(OPRAExg exgName) {
	    exgMask |= (1 << ExgBit(exgName));
	}

	inline void removeExg(OPRAExg exgName) {
		exgMask &= ~(1 << ExgBit(exgName));
	}

	inline bool hasExg(OPRAExg exgName) {
        return exgMask & (1 << ExgBit(exgName));
	}

    inline bool hasSingleExg(OPRAExg exg) const {
        int singleExgMask = (1 << ExgBit(exg));
        return exgMask == singleExgMask;
    }

	OptCompPrice(){
        size = 0;
        price = 0.0;
        exgMask = 0;
    }
    
};

class CompOrderBook
	{
	

	public:

		struct alignas(8) Exchange
		{
            // Two "used" variables can be used to track, one for bid and one for ask
            // For an exchange only one side of the orderbook could be set either bid or ask
            // unsigned char bidUsed;
            // unsigned char askUsed;
            // while recalculating best price,can check if the exchange is used for bid or ask
			unsigned char used;

			OPRAExg ExgName;

			int bidSize;
			int askSize;

			double bidPrice;
			double askPrice;

			Exchange(){
                used = 0;
                ExgName = OPRAExg::PLACE_HOLDER; 
                bidSize = 0;
                askSize = 0;
                bidPrice = 0.0;
                askPrice = 0.0;
            }

			Exchange(const OptQuoteMsg& trQuote)
            {
                used = 1; 
                ExgName = trQuote.ExgName;
                bidSize = trQuote.ExgBidSize;   
                askSize = trQuote.ExgAskSize;
                bidPrice = trQuote.ExgBid;
                askPrice = trQuote.ExgAsk;
            }

			void setExchange(const OptQuoteMsg& quote, bool isBid) {
                used = 1; 
                ExgName = quote.ExgName;
                if (isBid) {
                    bidSize = quote.ExgBidSize;
                    bidPrice = quote.ExgBid;
                } else {
                    askSize = quote.ExgAskSize;
                    askPrice = quote.ExgAsk;
                }
			}

		};

		CompOrderBook()
        {
            bestBid = OptCompPrice();
            bestOffer = OptCompPrice();
            // This can cause a bug if PLACE_HOLDER is not the last enum value
            // Safer to use a named constant NUM_OPRA_EXCHANGES instead of relying on enum ordering
            // m_exchanges.resize(NUM_OPRA_EXCHANGES);
            m_exchanges.resize(static_cast<size_t>(OPRAExg::PLACE_HOLDER));
        }

		inline OptCompPrice getBestBid() { return bestBid; }
		inline OptCompPrice getBestAsk() { return bestOffer; }
  
        // Quote is passed as a reference to avoid unnecessary copies
		void updateBook(const OptQuoteMsg& quote)
        {
            // No checks are made if the exchange is part of the OPRAExg enum
            // Assumed quotes come from a known exchange
            int exgIndex = ExgBit(quote.ExgName);
            

            if(isValidQuote(quote.ExgBid, quote.ExgBidSize))[[likely]]{
                updateBid(quote, exgIndex);
            }

            if(isValidQuote(quote.ExgAsk, quote.ExgAskSize))[[likely]]{
                updateAsk(quote, exgIndex);
            }
        
        }   


	private:
		OptCompPrice bestBid, bestOffer;
        
        // Fixed 18 OPRA exchanges
        // std::array<Exchange, 18>
        // faster access, no heap
        // std::vector<Exchange> 
        // acceptable as, resize once in constructor, no further allocs
		std::vector<Exchange> m_exchanges;

        inline bool isValidQuote(opt_price_t price, opt_volume_t size) {
            return size > 0 && price > 0;
        }

        inline bool isEqualPrice(opt_price_t a, opt_price_t b) const {
            // Double camparision can cause issues due to precision errors
            constexpr opt_price_t EPSILON = 0.0000001;  // Precision threshold - adjust as needed
            return std::abs(a - b) < EPSILON;
        }

        inline void setBestPrice(OptCompPrice& best, opt_price_t price, opt_volume_t size, OPRAExg exg) {
            // Only exchange with best price 
            // The previous mask is discarded, in the mask this exchange is set 
            best.price = price;
            best.size = size;
            best.SetExg(0); 
            best.addExg(exg);
        }
        
        template<bool IsBid>
        inline void recalculateBestPrice() {
            OptCompPrice& bestPrice = IsBid ? bestBid : bestOffer;
            opt_price_t bestValue = IsBid ? 0.0 : std::numeric_limits<opt_price_t>::max();
            
            // Reset best price
            bestPrice.price = bestValue;
            bestPrice.size = 0;
            bestPrice.exgMask = 0;
            
            // Use pointer for faster access
            const Exchange* exPtr = m_exchanges.data();
            for (size_t i = 0; i < m_exchanges.size(); ++i, ++exPtr) {
                // Get the appropriate price and size based on side
                opt_price_t price = IsBid ? exPtr->bidPrice : exPtr->askPrice;
                opt_volume_t size = IsBid ? exPtr->bidSize : exPtr->askSize;
                
                if (exPtr->used && size > 0 && price > 0) {
                    bool isBetter = IsBid ? (price > bestValue) : (price < bestValue);
                    if (isBetter) {
                        bestValue = price;
                        setBestPrice(bestPrice, price, size, exPtr->ExgName);
                    } else if (isEqualPrice(price, bestValue)) {
                        bestPrice.size += size;
                        bestPrice.addExg(exPtr->ExgName);
                    }
                }
            }
        }

        inline void recalculateBestBid() {
            recalculateBestPrice<true>();
        }

        inline void recalculateBestAsk() {
            recalculateBestPrice<false>();
        }
        
        template<bool IsBid>
        inline void updateSide(const OptQuoteMsg& quote, int exgIndex) {
            OptCompPrice& bestPrice = IsBid ? bestBid : bestOffer;
            
            // Get the appropriate old values based on side
            opt_price_t oldPrice = IsBid ? m_exchanges[exgIndex].bidPrice : m_exchanges[exgIndex].askPrice;
            opt_volume_t oldSize = IsBid ? m_exchanges[exgIndex].bidSize : m_exchanges[exgIndex].askSize;
            bool wasInBestLevel = bestPrice.hasExg(quote.ExgName);
            
            // Update the exchange data
            m_exchanges[exgIndex].setExchange(quote, IsBid);
            
            // Get current quote price and size based on side
            opt_price_t quotePrice = IsBid ? quote.ExgBid : quote.ExgAsk;
            opt_volume_t quoteSize = IsBid ? quote.ExgBidSize : quote.ExgAskSize;
            
            // Price comparison - different for bid vs ask
            bool isBetter = IsBid ? 
                            (quotePrice > bestPrice.price) : 
                            (quotePrice < bestPrice.price);
            
            if (bestPrice.size == 0 || isBetter) {
                // New best price
                setBestPrice(bestPrice, quotePrice, quoteSize, quote.ExgName);
            } 
            else if (isEqualPrice(quotePrice, bestPrice.price)) {
                // Same price, check if exchange already exists
                if (wasInBestLevel) {
                    // Exchange was already at best level - update its size contribution
                    bestPrice.size = bestPrice.size - oldSize + quoteSize;
                } else {
                    // Exchange is newly joining this price level
                    bestPrice.size += quoteSize;
                    bestPrice.addExg(quote.ExgName);
                }
            } 
            else if(wasInBestLevel) {
                // Exchange leaving best price level
                if(bestPrice.hasSingleExg(quote.ExgName)) {
                    // Was the only exchange at this level - need full recalc
                    if(IsBid) {
                        recalculateBestBid();
                    } else {
                        recalculateBestAsk();
                    }
                } else {
                    // Other exchanges at this level - just remove this one
                    bestPrice.size -= oldSize;
                    bestPrice.removeExg(quote.ExgName);
                }
            }
        }

        // Simple wrapper functions to maintain existing interface
        inline void updateBid(const OptQuoteMsg& quote, int exgIndex) {
            updateSide<true>(quote, exgIndex);
        }

        inline void updateAsk(const OptQuoteMsg& quote, int exgIndex) {
            updateSide<false>(quote, exgIndex);
        }

	};

int main() {
    // Test basic functionality first
    CompOrderBook orderBook;
    
    // Create a quote for BOX exchange
    OptQuoteMsg quote;
    quote.ExgName = OPRAExg::BOX;
    quote.ExgBid = 100.5;
    quote.ExgAsk = 101.0;
    quote.ExgBidSize = 50;
    quote.ExgAskSize = 40;
    
    // Update the order book with the quote
    orderBook.updateBook(quote);
    
    // Verify the best bid and ask
    OptCompPrice bestBid = orderBook.getBestBid();
    OptCompPrice bestAsk = orderBook.getBestAsk();
    
    cout << "Basic test:" << endl;
    cout << "Best Bid: Price = " << bestBid.price << ", Size = " << bestBid.size << ", ExgMask = " << bestBid.exgMask << std::endl;
    cout << "Best Ask: Price = " << bestAsk.price << ", Size = " << bestAsk.size << ", ExgMask = " << bestAsk.exgMask << std::endl;
    
    assert(bestBid.price == 100.5);
    assert(bestBid.size == 50);
    assert(bestBid.exgMask & (1 << ExgBit(OPRAExg::BOX))); // Check if BOX is in the mask
    
    assert(bestAsk.price == 101.0);
    assert(bestAsk.size == 40);
    assert(bestAsk.exgMask & (1 << ExgBit(OPRAExg::BOX))); // Check if BOX is in the mask
    
    std::cout << "Basic test passed!" << std::endl << std::endl;
    
    // Fuzz test: 10k random quotes against naïve reference
}
